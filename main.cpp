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

#include <iostream>

#include <thread>
#include <conf/yaml.hpp>

#include <net/addrs.hpp>
#include <net/tcp.hpp>

#include <event/events.hpp>


class Bootstrap {
public:
    Bootstrap(int argc, char **argv) {
        if(argc != 1) {
            for(int i = 0; i < argc; ++i) {
                if(argv[i] == "--config" || argv[i] == "-c") {
                    this->_conf_path = argv[i+1];
                    break;
                }
            }
            if(!this->_conf_path.empty()) {
                std::cerr << "Configuration file is not found!" << std::endl;
                exit(1);
            }
        } else this->_conf_path = "/var/log/OpenDPI/default.yaml";
        try {
            this->_reader = std::make_unique<conf::RyamlConfigReader>(this->_conf_path);
        } catch(const std::system_error& e) {
            if(e.code() == std::errc::no_such_file_or_directory)
                std::cerr << this->_conf_path << " is not exists" << std::endl;
            if(e.code() == std::errc::permission_denied)
                std::cerr << this->_conf_path << " is permission denied" << std::endl;
            exit(1);
        } catch (const std::runtime_error& e) {
            std::cerr << this->_conf_path << " is undefined error: " << e.what() << std::endl;
            exit(2);
        }
    }
    Bootstrap(const Bootstrap&) = delete;
    Bootstrap(Bootstrap&&) = delete;
    ~Bootstrap() = default;

    conf::IConfigReader* get_reader() {
        return this->_reader.get();
    };

private:
    std::unique_ptr<conf::IConfigReader> _reader;
    std::string _conf_path;
};

int main([[maybe_unused]]int argc, [[maybe_unused]]char **argv) {
    Bootstrap bts(argc, argv);
    // conf::RyamlConfigReader reader = bts.get_reader();


    return 0;
}