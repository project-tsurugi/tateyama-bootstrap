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

#include <cstdlib>
#include <filesystem>
#include <optional>
#include <string>

#include <gtest/gtest.h>

#include "tateyama/process/base_path.h"

namespace tateyama::process {

TEST(base_path_test, from_running_executable) {
    std::error_code error{};
    auto self = std::filesystem::canonical("/proc/self/exe", error);
    if (error) {
        GTEST_SKIP() << "/proc/self/exe is not available";
    }

    // TSURUGI_HOME must not affect the result
    std::optional<std::string> saved{};
    if (auto* home = std::getenv("TSURUGI_HOME"); home != nullptr) {
        saved = home;
    }
    setenv("TSURUGI_HOME", "/tmp/base_path_test_not_used", 1);
    auto base = get_base_path();
    if (saved) {
        setenv("TSURUGI_HOME", saved->c_str(), 1);
    } else {
        unsetenv("TSURUGI_HOME");
    }

    EXPECT_EQ(std::filesystem::path(base.string()), self.parent_path().parent_path());
}

}  // namespace tateyama::process
