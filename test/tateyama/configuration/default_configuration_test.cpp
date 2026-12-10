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
#include <fstream>
#include <sstream>
#include <string>

#include <unistd.h>

#include <gtest/gtest.h>
#include <tateyama/api/configuration.h>
#include "tateyama/configuration/bootstrap_configuration.h"

namespace tateyama::configuration {

class default_configuration_test : public ::testing::Test {
public:
    void SetUp() override {
        directory_ = std::filesystem::temp_directory_path() / ("default_configuration_test_" + std::to_string(::getpid()));
        std::filesystem::remove_all(directory_);
        std::filesystem::create_directories(directory_);
    }

    void TearDown() override {
        std::filesystem::remove_all(directory_);
    }

protected:
    std::filesystem::path directory_{};

    void put(std::string const& name, std::string const& content) {
        std::ofstream output{directory_ / name};
        output << content;
    }

    static std::shared_ptr<tateyama::api::configuration::whole> create(std::string const& defaults, std::string const& content = "") {
        std::istringstream stream{content};
        return std::make_shared<tateyama::api::configuration::whole>(stream, defaults);
    }
};

TEST_F(default_configuration_test, value_from_file) {
    put("example.ini", "[default_configuration_test]\nkey=value\n");

    auto conf = create(default_configuration(directory_));

    auto section = conf->get_section("default_configuration_test");
    ASSERT_TRUE(section);
    EXPECT_EQ(section->get<std::string>("key"), "value");
}

TEST_F(default_configuration_test, value_from_file_overridden) {
    put("example.ini", "[default_configuration_test]\nkey=value\n");

    auto conf = create(default_configuration(directory_), "[default_configuration_test]\nkey=overridden\n");

    auto section = conf->get_section("default_configuration_test");
    ASSERT_TRUE(section);
    EXPECT_EQ(section->get<std::string>("key"), "overridden");
}

TEST_F(default_configuration_test, duplicate_with_built_in) {
    put("example.ini", "[system]\ndefault_configuration_test=1\n");

    EXPECT_THROW(default_configuration(directory_), tgctl::runtime_error);
}

TEST_F(default_configuration_test, duplicate_between_files) {
    put("example1.ini", "[default_configuration_test]\nkey1=value\n");
    put("example2.ini", "[default_configuration_test]\nkey2=value\n");

    EXPECT_THROW(default_configuration(directory_), tgctl::runtime_error);
}

TEST_F(default_configuration_test, invalid_file) {
    put("example.ini", "[default_configuration_test\nkey=value\n");

    EXPECT_THROW(default_configuration(directory_), tgctl::runtime_error);
}

TEST_F(default_configuration_test, no_directory) {
    EXPECT_EQ(default_configuration(directory_ / "missing"), std::string{default_configuration()});
}

TEST_F(default_configuration_test, other_files_ignored) {
    put("example.txt", "[default_configuration_test]\nkey=value\n");

    auto conf = create(default_configuration(directory_));

    EXPECT_FALSE(conf->get_section("default_configuration_test"));
}

TEST_F(default_configuration_test, key_outside_section) {
    put("example.ini", "key=value\n[default_configuration_test]\nkey=value\n");

    EXPECT_THROW(default_configuration(directory_), tgctl::runtime_error);
}

TEST_F(default_configuration_test, empty_directory) {
    EXPECT_EQ(default_configuration(directory_), std::string{default_configuration()});
}

TEST_F(default_configuration_test, not_directory) {
    put("example.ini", "[default_configuration_test]\nkey=value\n");

    EXPECT_THROW(default_configuration(directory_ / "example.ini"), tgctl::runtime_error);
}

TEST_F(default_configuration_test, broken_link_other_than_ini_ignored) {
    put("example.ini", "[default_configuration_test]\nkey=value\n");
    std::filesystem::create_symlink(directory_ / "missing", directory_ / "zz.txt");

    auto conf = create(default_configuration(directory_));

    auto section = conf->get_section("default_configuration_test");
    ASSERT_TRUE(section);
    EXPECT_EQ(section->get<std::string>("key"), "value");
}

TEST_F(default_configuration_test, broken_link_ini) {
    std::filesystem::create_symlink(directory_ / "missing", directory_ / "example.ini");

    EXPECT_THROW(default_configuration(directory_), tgctl::runtime_error);
}

TEST_F(default_configuration_test, sub_directory_ignored) {
    std::filesystem::create_directories(directory_ / "sub.ini");
    put("sub.ini/example.ini", "[default_configuration_test]\nkey=value\n");

    auto conf = create(default_configuration(directory_));

    EXPECT_FALSE(conf->get_section("default_configuration_test"));
}

TEST_F(default_configuration_test, bootstrap_value_from_file) {
    put("example.ini", "[default_configuration_test]\nkey=value\n");
    std::filesystem::create_directories(directory_ / "etc");
    {
        std::ofstream output{directory_ / "etc" / "tsurugi.ini"};
        output << "[system]\npid_directory=/tmp\n";
    }

    auto conf = bootstrap_configuration::create_bootstrap_configuration((directory_ / "etc" / "tsurugi.ini").string(), directory_);

    ASSERT_TRUE(conf.valid());
    auto section = conf.get_configuration()->get_section("default_configuration_test");
    ASSERT_TRUE(section);
    EXPECT_EQ(section->get<std::string>("key"), "value");
}

TEST_F(default_configuration_test, bootstrap_value_from_file_overridden) {
    put("example.ini", "[default_configuration_test]\nkey=value\n");
    std::filesystem::create_directories(directory_ / "etc");
    {
        std::ofstream output{directory_ / "etc" / "tsurugi.ini"};
        output << "[system]\npid_directory=/tmp\n[default_configuration_test]\nkey=overridden\n";
    }

    auto conf = bootstrap_configuration::create_bootstrap_configuration((directory_ / "etc" / "tsurugi.ini").string(), directory_);

    ASSERT_TRUE(conf.valid());
    auto section = conf.get_configuration()->get_section("default_configuration_test");
    ASSERT_TRUE(section);
    EXPECT_EQ(section->get<std::string>("key"), "overridden");
}

TEST_F(default_configuration_test, bootstrap_invalid_defaults) {
    put("example.ini", "[system]\ndefault_configuration_test=1\n");
    std::filesystem::create_directories(directory_ / "etc");
    {
        std::ofstream output{directory_ / "etc" / "tsurugi.ini"};
        output << "[system]\npid_directory=/tmp\n";
    }

    auto conf = bootstrap_configuration::create_bootstrap_configuration((directory_ / "etc" / "tsurugi.ini").string(), directory_);

    EXPECT_FALSE(conf.valid());
}

}  // namespace tateyama::configuration
