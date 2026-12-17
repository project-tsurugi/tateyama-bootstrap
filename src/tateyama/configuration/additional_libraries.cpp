/*
 * Copyright 2022-2026 Project Tsurugi.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
#include "additional_libraries.h"

#include <sstream>
#include <string>

#include <boost/algorithm/string/trim.hpp>
#include <boost/property_tree/ini_parser.hpp>
#include <boost/property_tree/ptree.hpp>

#include "tateyama/tgctl/runtime_error.h"

namespace tateyama::configuration {

namespace {

[[noreturn]] void throw_not_file_name(std::string const& section, std::string const& key, std::string const& value) {
    throw tgctl::runtime_error(monitor::reason::internal,
        "the additional library must be a file name: " + section + "." + key + "=" + value);
}

} // namespace

std::vector<std::filesystem::path> additional_libraries(
        std::string_view defaults,
        tateyama::api::configuration::whole& configuration,
        std::filesystem::path const& library_directory) {
    boost::property_tree::ptree default_tree{};
    std::istringstream stream{std::string{defaults}};
    boost::property_tree::read_ini(stream, default_tree);

    std::string const key{ADDITIONAL_LIBRARY_KEY};
    std::vector<std::filesystem::path> results{};
    for (auto&& [name, section] : default_tree) {
        // only the sections whose default values have the key: the key cannot be added only in the configuration file
        if (section.find(key) == section.not_found()) {
            continue;
        }
        auto value = configuration.get_section(name)->get<std::string>(key).value_or("");
        boost::algorithm::trim(value);
        if (value.empty()) {
            continue;
        }
        std::filesystem::path file{value};
        if (file != file.filename() || file == "." || file == "..") {
            throw_not_file_name(name, key, value);
        }
        results.emplace_back(library_directory / file);
    }
    return results;
}

} // namespace tateyama::configuration
