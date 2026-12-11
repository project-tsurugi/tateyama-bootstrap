/*
 * Copyright 2018-2026 Project Tsurugi.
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

#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include <gtest/gtest.h>
#include <glog/logging.h>
#include <tateyama/api/configuration.h>
#include "tateyama/configuration/bootstrap_configuration.h"

namespace tateyama::testing {
namespace {
class error_log_capture final : public google::LogSink {
public:
    error_log_capture() : previous_minloglevel_(FLAGS_minloglevel) {
        FLAGS_minloglevel = 0;
        google::AddLogSink(this);
    }
    ~error_log_capture() override {
        google::RemoveLogSink(this);
        FLAGS_minloglevel = previous_minloglevel_;
    }
    void send(google::LogSeverity severity, char const*, char const*, int,
              std::tm const*, char const* message, std::size_t length) override {
        if (severity < google::GLOG_ERROR) return;
        std::lock_guard lock{mutex_};
        errors_.append(message, length).append("\n");
    }
    [[nodiscard]] std::string errors() const {
        std::lock_guard lock{mutex_};
        return errors_;
    }
private:
    int previous_minloglevel_{};
    mutable std::mutex mutex_{};
    std::string errors_{};
};

class temporary_ini {
public:
    explicit temporary_ini(std::string const& content) {
        auto pattern = (std::filesystem::temp_directory_path() / "bootstrap-dds-config-XXXXXX").string();
        std::vector<char> buffer(pattern.begin(), pattern.end());
        buffer.push_back('\0');
        auto* directory = ::mkdtemp(buffer.data());
        if (!directory) throw std::runtime_error("cannot create temporary configuration directory");
        directory_ = directory;
        std::ofstream output{path()};
        output << content;
        if (!output) throw std::runtime_error("cannot write temporary configuration");
    }
    ~temporary_ini() {
        std::error_code error{};
        std::filesystem::remove_all(directory_, error);
    }
    [[nodiscard]] std::filesystem::path path() const { return directory_ / "tsurugi.ini"; }
private:
    std::filesystem::path directory_{};
};
} // namespace

TEST(data_dispatch_configuration_test, defaults_and_overrides) {
    std::stringstream empty{};
    tateyama::api::configuration::whole defaults{empty, tateyama::configuration::default_configuration()};
    auto* section = defaults.get_section("data_dispatch");
    ASSERT_NE(nullptr, section);
    EXPECT_EQ(false, section->get<bool>("enabled"));
    EXPECT_EQ("", section->get<std::string>("dds_id").value_or(""));
    EXPECT_EQ(false, section->get<bool>("dev_dummy_compiler"));

    std::stringstream ss{"[data_dispatch]\nenabled=true\ndds_id=dds-1\n"};
    tateyama::api::configuration::whole configured{ss, tateyama::configuration::default_configuration()};
    auto* configured_section = configured.get_section("data_dispatch");
    EXPECT_EQ(true, configured_section->get<bool>("enabled"));
    EXPECT_EQ("dds-1", configured_section->get<std::string>("dds_id"));
    EXPECT_EQ(false, configured_section->get<bool>("dev_dummy_compiler"));
}

TEST(data_dispatch_configuration_test, properties_are_known_configuration_properties) {
    temporary_ini input{"[data_dispatch]\nenabled=true\ndds_id=dds-1\ndev_dummy_compiler=true\n"};
    error_log_capture capture{};
    // Use a real file: configuration validation does not run for the stream constructor.
    api::configuration::whole configured{input.path().string(), configuration::default_configuration()};
    auto* section = configured.get_section("data_dispatch");
    ASSERT_NE(nullptr, section);
    EXPECT_EQ(true, section->get<bool>("dev_dummy_compiler"));
    EXPECT_TRUE(capture.errors().empty()) << capture.errors();
}
} // namespace tateyama::testing
