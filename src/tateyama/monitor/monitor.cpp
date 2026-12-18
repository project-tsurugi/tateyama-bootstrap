/*
 * Copyright 2022-2024 Project Tsurugi.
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
#include <array>
#include <ctime>
#include <iostream>

#include "monitor.h"

namespace tateyama::monitor {

std::ostream& operator<<(std::ostream& os, const json_escaped& value) {
    static constexpr std::array<char, 16> hex{'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'a', 'b', 'c', 'd', 'e', 'f'};
    for (char ch : value.value_) {
        switch (ch) {
        case '"': os << R"(\")"; break;
        case '\\': os << R"(\\)"; break;
        case '\b': os << R"(\b)"; break;
        case '\f': os << R"(\f)"; break;
        case '\n': os << R"(\n)"; break;
        case '\r': os << R"(\r)"; break;
        case '\t': os << R"(\t)"; break;
        default: {
            auto uch = static_cast<unsigned char>(ch);
            if (uch < 0x20U || uch == 0x7fU) {
                os << R"(\u00)" << hex.at(uch >> 4U) << hex.at(uch & 0x0fU);
            } else {
                os << ch;
            }
            break;
        }
        }
    }
    return os;
}

monitor::monitor(std::string& file_name) : strm_(fstrm_), is_filestream_(true) {
    fstrm_.open(file_name, std::ios_base::out | std::ios_base::trunc);
}
monitor::monitor(std::ostream& os) : strm_(os), is_filestream_(false) {
}

monitor::~monitor() {
    if (is_filestream_) {
        fstrm_.close();
    }
}

void monitor::start() {
    strm_ << "{ " << TIME_STAMP << time(nullptr)
          << ", " << KIND_START << " }\n";
    strm_.flush();
}

void monitor::finish(reason rc) {
    if (rc == reason::absent) {
        strm_ << "{ " << TIME_STAMP << time(nullptr) << ", "
              << KIND_FINISH << ", " << STATUS << R"(success" })" << '\n';
    } else {
        strm_ << "{ " << TIME_STAMP << time(nullptr) << ", "
              << KIND_FINISH << ", " << STATUS << R"(failure", )"
              << REASON << to_string_view(rc) << R"(" })" << '\n';
    }
    strm_.flush();
}

void monitor::progress(float ratio) {
    strm_ << "{ " << TIME_STAMP << time(nullptr) << ", "
          << KIND_PROGRESS << ", " << PROGRESS << ratio << " }\n";
    strm_.flush();
}

void monitor::status(tateyama::monitor::status stat) {
    strm_ << "{ " << TIME_STAMP << time(nullptr) << ", "
          << KIND_DATA << ", " << FORMAT_STATUS << ", " << STATUS << to_string_view(stat) << "\" }\n";
    strm_.flush();
}

void monitor::session_info(std::string_view session_id,
                           std::string_view label,
                           std::string_view application,
                           std::string_view  user,
                           std::string_view start_at,
                           std::string_view connection_type,
                           std::string_view connection_info) {
    strm_ << "{ " << TIME_STAMP << time(nullptr) << ", "
          << KIND_DATA << ", " << FORMAT_SESSION_INFO << ", "
          << SESSION_ID << "\":" << json_escaped(session_id) << "\" , "
          << LABEL << json_escaped(label) << "\", "
          << APPLICATION << json_escaped(application) << "\", "
          << USER << json_escaped(user) << "\", "
          << START_AT << json_escaped(start_at) << "\", "
          << CONNECTION_TYPE << json_escaped(connection_type) << "\", "
          << CONNECTION_INFO << json_escaped(connection_info) << "\" }\n";
    strm_.flush();
}

void monitor::dbstats_description(std::string_view data) {
    strm_ << "{ " << TIME_STAMP << time(nullptr) << ", "
          << KIND_DATA << ", " << FORMAT_DBSTATS_DESCRIPTION << ", "
          << METRICS << json_escaped(data) << "\" }\n";
    strm_.flush();
}

void monitor::dbstats(std::string_view data) {
    strm_ << "{ " << TIME_STAMP << time(nullptr) << ", "
          << KIND_DATA << ", " << FORMAT_DBSTATS << ", "
          << METRICS << json_escaped(data) << "\" }\n";
    strm_.flush();
}

void monitor::config_item(std::string_view section,
                          std::string_view key,
                          std::string_view value) {
    strm_ << "{ " << TIME_STAMP << time(nullptr) << ", "
          << KIND_DATA << ", " << FORMAT_CONFIG << ", "
          << SECTION << json_escaped(section) << "\", "
          << KEY << json_escaped(key) << "\", "
          << VALUE << json_escaped(value) << "\" }\n";
    strm_.flush();
}

}  // tateyama::monitor
