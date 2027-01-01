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

#include <gtest/gtest.h>
#include <array>

TEST(ArgParseTest, AllArgs) {
    std::array<char, 4096> buf{};
    std::string out;

    FILE* pipe = ::popen("./test_arg -t 127.0.0.1:8089 -c /root/conf.json -r /var/log/report.json -l warn", "r");
    if(!pipe) GTEST_FAIL();

    while(std::fgets(buf.data(), static_cast<int>(buf.size()), pipe)) {
        out.append(buf.data());
    }

    int status = ::pclose(pipe);
    EXPECT_EQ(status, 0);
    EXPECT_EQ(out, "target: 127.0.0.1:8089\nconf: /root/conf.json\nreport: /var/log/report.json\nloglevel: warn\n");
}

TEST(ArgParseTest, NAArgs) {
    std::array<char, 4096> buf{};
    std::string out;

    FILE* pipe = ::popen("./test_arg", "r");
    if(!pipe) GTEST_FAIL();

    while(std::fgets(buf.data(), static_cast<int>(buf.size()), pipe)) {
        out.append(buf.data());
    }

    int status = ::pclose(pipe);
    EXPECT_EQ(status, 0);
    EXPECT_EQ(out, "target is not set!\nconf is not set!\nreport is not set!\nloglevel is not set!\n");
}