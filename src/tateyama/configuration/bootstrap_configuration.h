/*
 * Copyright 2019-2023 Project Tsurugi.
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

#include <string_view>
#include <cstdlib>
#include <exception>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <filesystem>
#include <optional>

#include <tateyama/api/configuration.h>

#include "tateyama/tgctl/tgctl.h"
#include "tateyama/tgctl/runtime_error.h"
#include "instance_id_helper.h"

namespace tateyama::configuration {

static const std::string_view PID_FILE_PREFIX = "tsurugi";
static const char *ENV_CONF = "TSURUGI_CONF";  // NOLINT
static const char *ENV_HOME = "TSURUGI_HOME";  // NOLINT
static const std::filesystem::path HOME_CONF_FILE = std::filesystem::path("var/etc/tsurugi.ini");  // NOLINT
static const std::filesystem::path DEFAULTS_DIRECTORY = std::filesystem::path("share/tsurugi/defaults");  // NOLINT
static constexpr std::string_view DEFAULTS_FILE_EXTENSION = ".ini";

/**
 * @brief returns the built-in default configuration.
 * @return the built-in default configuration in INI format
 */
std::string_view default_configuration();

/**
 * @brief returns the default configuration directory of the running installation.
 * @return the default configuration directory (DEFAULTS_DIRECTORY under the installation directory)
 * @throws tgctl::runtime_error if the installation directory cannot be determined
 */
std::filesystem::path default_configuration_directory();

/**
 * @brief returns the default configuration, which consists of the built-in one and the default configuration files.
 * @details The default configuration files are the regular files whose names end with DEFAULTS_FILE_EXTENSION (".ini")
 *     in the given directory, read in the order of their names. Other entries, including sub-directories, are ignored.
 *     If the directory does not exist, this returns the built-in default configuration.
 * @param directory the default configuration directory
 * @return the default configuration in INI format
 * @throws tgctl::runtime_error if the directory exists but cannot be read as a directory,
 *     or if a default configuration file cannot be read, is not in valid INI format, has a key outside of sections,
 *     or has a section that is also defined in the built-in default configuration or in another default configuration file
 */
std::string default_configuration(std::filesystem::path const& directory);

class bootstrap_configuration {
public:
    /**
     * @brief creates the configuration from the configuration file and the default configuration.
     * @param file the configuration file, or empty to use TSURUGI_CONF or TSURUGI_HOME
     * @param defaults_directory_override the default configuration directory to use instead of that of the running
     *     installation (for tests); if not specified, that of the running installation is used
     * @return the created configuration, which is not valid if failed
     */
    static bootstrap_configuration create_bootstrap_configuration(
            std::string_view file,
            std::optional<std::filesystem::path> const& defaults_directory_override = std::nullopt) {
        try {
            return {file, defaults_directory_override};
        } catch (tgctl::runtime_error &e) {
            return {};
        }
    }
    std::shared_ptr<tateyama::api::configuration::whole> get_configuration() {
        instance_id_handler::setup(configuration_.get());
        return configuration_;
    }
    [[nodiscard]] std::filesystem::path lock_file() const {
        return lock_file_;
    }
    [[nodiscard]] std::string digest() {
        return digest(std::filesystem::canonical(conf_file_).string());
    }
    [[nodiscard]] bool valid() const {
        return valid_;
    }
    [[nodiscard]] std::filesystem::path conf_file() const {  // for test purpose
        return conf_file_;
    }
    /**
     * @brief returns the default configuration used to create this configuration.
     * @return the default configuration in INI format
     */
    [[nodiscard]] std::string const& defaults() const noexcept {
        return defaults_;
    }

private:
    std::filesystem::path conf_file_;
    std::filesystem::path lock_file_;
    std::shared_ptr<tateyama::api::configuration::whole> configuration_{};
    std::string defaults_{};
    bool valid_{};

    // should create this object via create_bootstrap_configuration()
    bootstrap_configuration() = default;
    bootstrap_configuration(std::string_view fname, std::optional<std::filesystem::path> const& defaults_directory_override) {
        auto* env_home = getenv(ENV_HOME);

        // tsurugi.ini
        if (!fname.empty()) {
            conf_file_ = std::filesystem::path(std::string(fname));
        } else {
            if (auto env_conf = getenv(ENV_CONF); env_conf != nullptr) {
                conf_file_ = std::filesystem::path(env_conf);
            } else {
                if (env_home != nullptr) {
                    conf_file_ = std::filesystem::path(env_home) / HOME_CONF_FILE;
                } else {
                    throw tgctl::runtime_error(monitor::reason::internal, "no configuration file specified");
                }
            }
        }
        // do sanity check for conf_file_
        std::error_code error;
        const bool result = std::filesystem::exists(conf_file_, error);
        if (!result || error) {
            throw tgctl::runtime_error(monitor::reason::internal, std::string("cannot find configuration file: ") + conf_file_.string());
        }
        if (std::filesystem::is_directory(conf_file_)) {
            throw tgctl::runtime_error(monitor::reason::internal, conf_file_.string() + " is a directory");
        }
        try {
            defaults_ = default_configuration(defaults_directory_override ? defaults_directory_override.value() : default_configuration_directory());
        } catch (tgctl::runtime_error const& e) {
            std::cerr << e.what() << '\n' << std::flush;
            throw;
        }
        configuration_ = tateyama::api::configuration::create_configuration(conf_file_.string(), defaults_);
        if (!configuration_) {
            valid_ = false;
            throw tgctl::runtime_error(monitor::reason::internal, conf_file_.string() + " contents are inappropriate");
        }

        if (env_home != nullptr) {
            configuration_->base_path(std::filesystem::path(env_home));
        }
        if (auto system_config = configuration_->get_section("system"); system_config) {
            if (auto pid_dir = system_config->get<std::filesystem::path>("pid_directory"); pid_dir) {
                const std::filesystem::path& directory = pid_dir.value();

                std::string pid_file_name(PID_FILE_PREFIX);
                pid_file_name += "-";
                pid_file_name += digest(std::filesystem::canonical(conf_file_).string());
                pid_file_name += ".pid";
                lock_file_ = directory / std::filesystem::path(pid_file_name);
                valid_ = true;
                return;
            }
        }
        throw tgctl::runtime_error(monitor::reason::internal, "error in lock file location");
    }
    std::string digest(const std::string& path_string) {
        auto hash = std::hash<std::string>{}(path_string);
        std::ostringstream sstream;
        sstream << std::hex << std::setfill('0')
                << std::setw(sizeof(hash) * 2) << hash;
        return sstream.str();
    }
};

tgctl::return_code config();
tgctl::return_code config_defaults();

} // namespace tateyama::configuration
