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
#include <net/addrs.hpp>
#include <iostream>

int main(int argc, char **argv) {
    conf::ArgParser parser(argc, argv);
    parser.add_arg(
        {
            .name = "target",
            .flags = {"-t", "--target"},
        }
    ).add_arg(
        {
            .name = "conf",
            .flags = {"-c", "--conf", "--configuration"}
        }
    ).add_arg(
        {
            .name = "report",
            .flags = {"-r", "--report", "--report-file"}
        }
    ).add_arg(
        {
            .name = "loglevel",
            .flags = {"-l", "--log-level"}
        }
    ).parse();

    if(parser.has("target")) std::cout << "target: " << parser.get<net::SocketAddr>("target") << std::endl;
    else std::cout << "target is not set!" << std::endl;

    if(parser.has("conf")) std::cout << "conf: " << parser.get<std::string>("conf") << std::endl;
    else std::cout << "conf is not set!" << std::endl;

    if(parser.has("report")) std::cout << "report: " << parser.get<std::string>("report") << std::endl;
    else std::cout << "report is not set!" << std::endl;

    if(parser.has("loglevel")) std::cout << "loglevel: " << parser.get<std::string>("loglevel") << std::endl;
    else std::cout << "loglevel is not set!" << std::endl;

    return 0;
}