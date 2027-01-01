# 7. Парсинг аргументов командной строки. `conf::ArgParser`

`conf::ArgParser` - Класс для обработки аргументов командной строки. В конструкторе принимает сырые аргументы из функции `main` `int argc, char **argv`.

Перед получением аргументов с необходимым типом данных, необходимо передать в объект класса схему аргументов.
Пример парсинга:
```cpp
#include <conf/args.hpp>
#include <net/addrs.hpp>

int main(int argc, char **argv) {

    conf::ArgParser parser(argc, argv);
    parser.add_arg(
        {
            .name = "host",
            .flags = {"-h", "--host"},
        }
    ).add_arg(
        {
            .name = "target",
            .flags = {"-t", "--target"},
        }
    ).add_arg(
        {
            .name = "log",
            .flags = {"-l", "--log", "--log-file"},
        }
    ).parse();

    net::SocketAddr host;
    net::SocketAddr target;
    std::string logfile;

    if(parser.has("host")) 
        host = parser.get<net::SocketAddr>("host");
    if(parser.has("target"))
        target = parser.get<net::SocketAddr>("target");
    if(parser.has("log"))
        logfile = parser.get<std::string>("log");

    return 0;
}
```

Добавление аргументов реализовано в виде chain-calls, что позволяет указать необходимые аргументы в декларативном стиле.
Функция `add_arg` принимает структуру conf::ArgOpt, в которой необходимо указать поля `name` (Каноничное название поля, по этому имени парсер ищет значение) и `flags` (Флаги для пользователя, может быть множество). Поле `value` необходимо оставить стандартным, так как там будет хранится значение.

Функция `parse` проводит парсинг всех аргументов.
Функция `has` проверяет наличие значения у аргумента.
Функция `get<T>` позволяет получить значение в необходимом формате.
Функция `getOr<T>` позволяет получить значение в необходимом формате или вернуть значение по умолчанию (На случай, когда необязательный аргумент должен иметь значение по умолчанию, или когда не удалось конвертировать значение).
