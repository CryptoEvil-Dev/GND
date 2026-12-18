# 6. События ввода-вывода. `event::EventCtl`

`event::EventCtl` — общий интерфейс проекта для ожидания готовности файловых
дескрипторов. Он принимает события чтения и записи и вызывает методы обработчика.
На BSD-совместимых системах, включая macOS, CMake автоматически выбирает backend
на `kqueue`; если `kqueue` недоступен, выбирается `epoll`. Код приложения при этом
работает с одним и тем же API.

## Как устроен цикл событий

1. Создайте `EventCtl` и подготовьте ресурс — например, TCP listener.
2. Реализуйте `event::IEventHandler` для этого ресурса.
3. Зарегистрируйте дескриптор через `add()`.
4. Вызовите `run()`: он ждёт события и вызывает соответствующие методы обработчика.
5. Когда наблюдение больше не нужно, вызовите `del()`. Чтобы завершить `run()`,
   вызовите `stop()`.

Для `kqueue` чтение и запись регистрируются как отдельные фильтры. Это деталь
реализации: пользовательский код задаёт привычные флаги `EPOLLIN` и `EPOLLOUT`,
а `EventCtl` преобразует их в операции backend.

## Флаги событий

- `EPOLLIN` — дескриптор готов к чтению.
- `EPOLLOUT` — дескриптор готов к записи.
- `EPOLLET` — запрашивает edge-triggered поведение; в `kqueue` оно реализовано
  через `EV_CLEAR`.
- Ошибка и закрытие соединения передаются через `on_err()` и `on_hup()`.
  `EPOLLERR` и `EPOLLHUP` не нужно добавлять в маску при регистрации.

Для переносимого между Linux и BSD кода используйте только поддерживаемые
проектом флаги. Не включайте `<sys/epoll.h>` в прикладный код на BSD: заголовок
Linux там отсутствует, а совместимые флаги доступны через `<event/events.hpp>`.
Другие флаги epoll, например `EPOLLONESHOT` и `EPOLLRDHUP`, этим API не
гарантируются.

## Методы `EventCtl`

```cpp
void add(int fd, uint32_t flags, IEventHandler& callback);
void del(int fd);
void mod(int fd, uint32_t flags);
void set(int fd, uint32_t flag);
void unset(int fd, uint32_t flag);
void run();
void stop();
```

- `add()` начинает наблюдение за `fd` и связывает его с обработчиком.
- `del()` прекращает наблюдение.
- `mod()` заменяет текущую маску флагов.
- `set()` добавляет флаг к текущей маске.
- `unset()` убирает флаг из текущей маски.
- `run()` запускает цикл ожидания событий; вызов блокируется до `stop()` или
  ошибки ожидания.
- `stop()` безопасно будит ожидающий цикл и просит его завершиться. Его можно
  вызвать из обработчика или из другого потока.

`add()` для уже зарегистрированного дескриптора, а также `mod()`, `set()`,
`unset()` или `del()` для незарегистрированного дескриптора приводят к ошибке.
Для обычного валидного, но незарегистрированного дескриптора это
`std::runtime_error`; отрицательные или выходящие за диапазон дескрипторы
в epoll-backend могут привести к `std::out_of_range`.

## Интерфейс обработчика

Обработчик реализует `event::IEventHandler`:

```cpp
class IEventHandler {
public:
    virtual void on_read(EventCtl& ctl) = 0;
    virtual void on_write(EventCtl& ctl) = 0;
    virtual void on_hup(EventCtl& ctl) = 0;
    virtual void on_err(EventCtl& ctl) = 0;
    virtual int fd() const = 0;
    virtual ~IEventHandler() = default;
};
```

Обычно `on_read()` вызывается для listener-а или сокета, из которого можно
читать, а `on_write()` — когда запись может продолжиться. `on_hup()` и `on_err()`
позволяют закрыть или удалить соединение при закрытии/ошибке.

### Минимальный пример: принять одно соединение

```cpp
#include <event/events.hpp>
#include <net/tcp.hpp>

#include <cerrno>
#include <system_error>

class AcceptOne final : public event::IEventHandler {
public:
    explicit AcceptOne(net::TcpListener& listener) : listener_(listener) {}

    void on_read(event::EventCtl& ctl) override {
        try {
            auto stream = listener_.accept();
            stream.close(); // Здесь приложение могло бы передать stream обработчику.
            ctl.stop();
        } catch(const std::system_error& error) {
            const int code = error.code().value();
            if(code != EAGAIN && code != EWOULDBLOCK) throw;
            // Слушатель уже не готов: дождёмся следующего события.
        }
    }

    void on_write(event::EventCtl&) override {}
    void on_hup(event::EventCtl& ctl) override { ctl.stop(); }
    void on_err(event::EventCtl& ctl) override { ctl.stop(); }
    int fd() const override { return listener_.descriptor(); }

private:
    net::TcpListener& listener_;
};

int main() {
    auto listener = net::TcpListener::bind(net::SocketAddr("127.0.0.1:8080"));
    if(!listener.set_nonblocking(true)) return 1;

    event::EventCtl events;
    AcceptOne handler(listener);
    events.add(handler.fd(), EPOLLIN, handler);
    events.run();
    events.del(handler.fd());
}
```

В реальном сервере после `accept()` нужно сохранить принятый `TcpStream` и
связанный с ним обработчик: объект stream закрывает свой дескриптор при
уничтожении. Listener и обработчик также должны оставаться живыми, пока
`EventCtl` использует их.

## Неблокирующий ввод-вывод

Дескрипторы, наблюдаемые циклом, следует использовать в неблокирующем режиме.
Готовность означает, что операция может продвинуться, но не гарантирует, что
весь запрошенный объём будет передан. При чтении и записи:

- обрабатывайте только фактически переданное число байт (`IoResult::bytes`);
- при `would_block()` возвращайтесь из callback и ждите следующего события;
- при частичной записи оставляйте остаток буфера и продолжайте при следующем
  `on_write()`;
- не повторяйте операцию в busy-loop при `would_block()`.

Пример схемы записи (предполагаются поля `stream_` и `output_`; добавьте
`#include <span>`):

```cpp
void on_write(event::EventCtl& ctl) override {
    auto result = stream_.write(std::span<char>(output_.data(), output_.size()));
    if(result.would_block()) return;
    if(result.error() || result.closed()) {
        ctl.del(stream_.descriptor());
        stream_.close();
        return;
    }

    output_.erase(0, result.bytes);
    if(output_.empty()) {
        ctl.mod(stream_.descriptor(), EPOLLIN);
    }
}
```

Если callback меняет регистрацию через `mod()`, задавайте полную требуемую маску:
например, `EPOLLIN` для ожидания чтения или `EPOLLOUT` для продолжения записи.
Это предотвращает постоянные события записи, которая обычно готова почти всегда.

## Время жизни и остановка

`EventCtl` хранит ссылку на переданный обработчик, а не его копию. Каждый
обработчик и связанный с ним объект должны жить до `del(fd)` и завершения
обработки текущего callback. Перед уничтожением обработчика снимите его
регистрацию.

`stop()` только сигнализирует циклу завершиться; сам `run()` возвращается после
обработки сигнала пробуждения. После возврата из `run()` можно снять оставшиеся
регистрации и уничтожить обработчики.

Только `stop()` предназначен для вызова из другого потока. Регистрацию и
изменение набора наблюдаемых дескрипторов выполняйте в потоке цикла событий,
например непосредственно из callback.

## Сборка

Backend выбирается автоматически при конфигурации CMake. В выводе конфигурации
появится одно из сообщений:

```text
EventCtl backend: kqueue
```

или

```text
EventCtl backend: epoll
```

Выбор определяется проверкой доступности системных заголовков и функций; вручную
менять прикладной код или подключать обе реализации не нужно.
