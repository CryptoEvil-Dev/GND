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

#include <conf/args.hpp>

namespace conf {
    ArgOpt* ArgParser::findByFlag(std::string_view flag) noexcept {
        for(auto& opt : _options) {
            if(std::find(opt.flags.begin(), opt.flags.end(), flag) != opt.flags.end()) {
                return &opt;
            }
        }
        return nullptr;
    }

    const ArgOpt* ArgParser::findByName(std::string_view name) const noexcept {
        for(const auto& opt : _options) {
            if(opt.name == name) return &opt;
        }
        return nullptr;
    }

    bool ArgParser::has(std::string_view name) const noexcept {
        const ArgOpt* opt = findByName(name);
        return opt && opt->value.has_value();
    }

    ArgParser& ArgParser::add_arg(const ArgOpt& arg) {
        _options.push_back(std::move(arg));
        return *this;
    }

    ArgParser& ArgParser::parse() {
        for(size_t i = 0; i < args.size(); ++i) {
            std::string_view token = args[i];

            ArgOpt* opt = findByFlag(token);
            if(!opt) {
                throw std::invalid_argument("Unknown option: " + std::string(token));
            }

            if(i+1 >= args.size()) {
                throw std::invalid_argument("Missing value for option: " + std::string(token));
            }

            opt->value = args[i+1];
        }
    }
}