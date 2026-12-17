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
#pragma once

#include <filesystem>
#include <string_view>
#include <vector>

#include <tateyama/api/configuration.h>

namespace tateyama::configuration {

/**
 * @brief the key of the additional library in each section of the configuration.
 */
static constexpr std::string_view ADDITIONAL_LIBRARY_KEY = "dev_additional_library";

/**
 * @brief the directory of the additional libraries, relative to the installation directory.
 */
static const std::filesystem::path ADDITIONAL_LIBRARY_DIRECTORY = std::filesystem::path("lib");  // NOLINT

/**
 * @brief returns the additional libraries to load.
 * @details The additional libraries are given by ADDITIONAL_LIBRARY_KEY in the sections whose default values have
 *     the key, in the order of the sections in the default configuration.
 *     Leading and trailing whitespace characters of each value are removed,
 *     and a library whose value is empty after that (e.g. cleared in the configuration file) is not loaded.
 *     Each value is a file name in the library directory (not "." nor "..").
 *     This does not check whether the files exist or are valid libraries;
 *     such errors are reported when the libraries are loaded.
 * @param defaults the default configuration in INI format
 * @param configuration the configuration
 * @param library_directory the directory of the additional libraries
 * @return the paths of the additional libraries, in the order to load
 * @throws tgctl::runtime_error if a value is not a file name
 */
std::vector<std::filesystem::path> additional_libraries(
        std::string_view defaults,
        tateyama::api::configuration::whole& configuration,
        std::filesystem::path const& library_directory);

} // namespace tateyama::configuration
