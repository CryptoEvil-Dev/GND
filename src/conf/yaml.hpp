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

#include <conf/iconf.hpp>
#include <memory>


namespace conf {

class RyamlConfigReader : public IConfigReader {
public:
    RyamlConfigReader(const std::string& path);
    RyamlConfigReader(const RyamlConfigReader&) = default;
    RyamlConfigReader(RyamlConfigReader&&) noexcept;
    ~RyamlConfigReader() override;

    RyamlConfigReader& operator = (const RyamlConfigReader&) = default;
    RyamlConfigReader& operator = (RyamlConfigReader&&) noexcept;

    std::optional<std::string_view> get_value(std::string_view path) const override;
    std::optional<std::vector<std::string_view>> get_sequence(std::string_view path) const override;

private:
    // ryml::Tree _tree;
    struct Impl;
    std::unique_ptr<Impl> _impl;
};

}