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

#include <string>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/version.hpp>
#if BOOST_VERSION < 108600
#include <boost/process/search_path.hpp>
#else
#define BOOST_PROCESS_VERSION 1
#include <boost/process/v1/search_path.hpp>
#endif

#include <gflags/gflags.h>

#include "tateyama/tgctl/runtime_error.h"

namespace tateyama::process {

/**
 * @brief returns the installation directory of the running executable.
 * @details The executables (bin/tgctl and libexec/tsurugidb) are placed one level below the installation directory,
 *     so this returns the parent of the directory that contains the running executable.
 *     The executable is located by /proc/self/exe, or by argv[0] recorded by gflags if /proc/self/exe is not available.
 * @return the installation directory
 * @throws tgctl::runtime_error if the location of the running executable cannot be determined
 */
inline boost::filesystem::path get_base_path() {
    boost::system::error_code ec{};
    if (auto self = boost::filesystem::canonical("/proc/self/exe", ec); !ec) {
        return self.parent_path().parent_path();
    }
    // GetArgvs() is empty before gflags parses the command line (GetArgv0() returns "UNKNOWN" in that case)
    auto const& argvs = gflags::GetArgvs();
    if (!argvs.empty()) {
        boost::filesystem::path argv0{argvs.front()};
        auto path_for_this = argv0.has_parent_path() ? argv0 : boost::process::search_path(argv0);
        if (!path_for_this.empty()) {
            if (auto resolved = boost::filesystem::canonical(path_for_this, ec); !ec) {
                return resolved.parent_path().parent_path();
            }
        }
    }
    throw tgctl::runtime_error(monitor::reason::internal, "cannot determine the installation directory of the running executable");
}

} //  tateyama::process
