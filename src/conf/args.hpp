/*
 * GND - GND Never Dies
 * Copyright (C) 2026 Daniil Kulikovsky (CryptoEvil-Dev)
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Affero General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU Affero General Public License for more details.
 *
 * You should have received a copy of the GNU Affero General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#pragma once

#include <net/addrs.hpp>
#include <vector>
#include <string_view>
#include <optional>
#include <span>

namespace conf {

struct ArgOpt{
    std::string_view name;
    std::vector<std::string_view> flags;
    std::optional<std::string_view> value = std::nullopt;
};

class ArgParser {
public:
    ArgParser(int argc, char **argv) noexcept :
        args(argc > 1 ? argv + 1 : argv, argc > 1 ? argc - 1 : 0) {};
    ArgParser(const ArgParser&) = default;
    ArgParser(ArgParser&&) = default;
    ~ArgParser() = default;

    ArgParser& operator = (const ArgParser&);
    ArgParser& operator = (ArgParser&&);

    ArgParser& parse();
    ArgParser& add_arg(const ArgOpt &arg);
    
    bool has(std::string_view name) const noexcept;

    template<typename T>
    std::optional<T> get(std::string_view key) const {
        const ArgOpt* opt = findByName(key);
        if(!opt || !opt->value.has_value()) {
            throw std::invalid_argument("Required missing argument: " + std::string(key));
        }
        return convert<T>(*opt->value, key);
    }

    template<typename T>
    std::optional<T> getOr(std::string_view key, T default_value) const {
        const ArgOpt* opt = findByName(key);
        if(!opt || !opt->value.has_value()) {
            return default_value;
        }
        return convert<T>(*opt->value, key);
    }

private:
    std::span<char*> args;
    std::vector<ArgOpt> _options;

    ArgOpt* findByFlag(std::string_view flag) noexcept;
    const ArgOpt* findByName(std::string_view name) const noexcept;

    template<typename T>
    static T convert(std::string_view raw, std::string_view name) {
        if constexpr (std::is_same_v<T, std::string_view>) return raw;
        else if constexpr (std::is_same_v<T, std::string>) return std::string(raw);
        else if constexpr (std::is_integral_v<T> && !std::is_same_v<T, bool>) {
            T value{};
            auto [ptr, ec] = std::from_chars(raw.data(), raw.data() + raw.size(), value);
            if(ec != std::errc{} || ptr != raw.data() + raw.size()) {
                throw std::invalid_argument("Invalid number for option: " + std::string(name));
            }
            return value;
        }
        else if constexpr (std::is_same_v<T, net::SocketAddr>) {
            return net::SocketAddr(raw);
        }
        else {
            static_assert(sizeof(T) == 0, "Unsupported type in ArgParse::get");
        }
    }
};

}