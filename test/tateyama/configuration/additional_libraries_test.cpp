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

#include <filesystem>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include <gtest/gtest.h>
#include <tateyama/api/configuration.h>
#include "tateyama/configuration/additional_libraries.h"
#include "tateyama/tgctl/runtime_error.h"

namespace tateyama::configuration {

class additional_libraries_test : public ::testing::Test {
protected:
    std::filesystem::path const directory_{"/opt/tsurugi/lib"};

    static std::shared_ptr<tateyama::api::configuration::whole> create(std::string const& defaults, std::string const& content = "") {
        std::istringstream stream{content};
        return std::make_shared<tateyama::api::configuration::whole>(stream, defaults);
    }

    std::vector<std::filesystem::path> collect(std::string const& defaults, std::string const& content = "") {
        auto conf = create(defaults, content);
        return additional_libraries(defaults, *conf, directory_);
    }
};

TEST_F(additional_libraries_test, empty) {
    EXPECT_TRUE(collect("").empty());
}

TEST_F(additional_libraries_test, no_key) {
    EXPECT_TRUE(collect("[a]\nkey=value\n").empty());
}

TEST_F(additional_libraries_test, simple) {
    auto results = collect("[a]\ndev_additional_library=liba.so\n");
    std::vector<std::filesystem::path> expected{directory_ / "liba.so"};
    EXPECT_EQ(results, expected);
}

TEST_F(additional_libraries_test, order_of_sections) {
    auto results = collect(
        "[b]\ndev_additional_library=libb.so\n"
        "[none]\nkey=value\n"
        "[a]\ndev_additional_library=liba.so\n"
        "[c]\ndev_additional_library=libc.so\n");
    std::vector<std::filesystem::path> expected{
        directory_ / "libb.so",
        directory_ / "liba.so",
        directory_ / "libc.so",
    };
    EXPECT_EQ(results, expected);
}

TEST_F(additional_libraries_test, empty_default) {
    auto results = collect(
        "[a]\ndev_additional_library=\n"
        "[b]\ndev_additional_library=libb.so\n");
    std::vector<std::filesystem::path> expected{directory_ / "libb.so"};
    EXPECT_EQ(results, expected);
}

// the value is set directly, because reading INI already removes the whitespace around the value
TEST_F(additional_libraries_test, whitespace_around_value) {
    std::string const defaults = "[a]\ndev_additional_library=liba.so\n";
    auto conf = create(defaults);
    conf->get_section("a")->set("dev_additional_library", " \t\r\nlibx.so \t\r\n");
    auto results = additional_libraries(defaults, *conf, directory_);
    std::vector<std::filesystem::path> expected{directory_ / "libx.so"};
    EXPECT_EQ(results, expected);
}

TEST_F(additional_libraries_test, whitespace_only_value) {
    std::string const defaults = "[a]\ndev_additional_library=liba.so\n[b]\ndev_additional_library=libb.so\n";
    auto conf = create(defaults);
    conf->get_section("a")->set("dev_additional_library", " \t\r\n \t\r\n");
    auto results = additional_libraries(defaults, *conf, directory_);
    std::vector<std::filesystem::path> expected{directory_ / "libb.so"};
    EXPECT_EQ(results, expected);
}

TEST_F(additional_libraries_test, cleared_in_configuration) {
    auto results = collect(
        "[a]\ndev_additional_library=liba.so\n"
        "[b]\ndev_additional_library=libb.so\n",
        "[a]\ndev_additional_library=\n");
    std::vector<std::filesystem::path> expected{directory_ / "libb.so"};
    EXPECT_EQ(results, expected);
}

TEST_F(additional_libraries_test, overridden_in_configuration) {
    auto results = collect(
        "[a]\ndev_additional_library=liba.so\n",
        "[a]\ndev_additional_library=libx.so\n");
    std::vector<std::filesystem::path> expected{directory_ / "libx.so"};
    EXPECT_EQ(results, expected);
}

TEST_F(additional_libraries_test, key_only_in_configuration) {
    // the key in a section whose default values do not have it is not used
    auto results = collect(
        "[a]\nkey=value\n",
        "[a]\ndev_additional_library=liba.so\n");
    EXPECT_TRUE(results.empty());
}

TEST_F(additional_libraries_test, not_file_name) {
    EXPECT_THROW(collect("[a]\ndev_additional_library=sub/liba.so\n"), tgctl::runtime_error);
}

TEST_F(additional_libraries_test, absolute_path) {
    EXPECT_THROW(collect("[a]\ndev_additional_library=/tmp/liba.so\n"), tgctl::runtime_error);
}

TEST_F(additional_libraries_test, dot) {
    EXPECT_THROW(collect("[a]\ndev_additional_library=.\n"), tgctl::runtime_error);
}

TEST_F(additional_libraries_test, dot_dot) {
    EXPECT_THROW(collect("[a]\ndev_additional_library=..\n"), tgctl::runtime_error);
}

TEST_F(additional_libraries_test, not_file_name_in_configuration) {
    EXPECT_THROW(collect(
        "[a]\ndev_additional_library=liba.so\n",
        "[a]\ndev_additional_library=../liba.so\n"), tgctl::runtime_error);
}

} // namespace tateyama::configuration
