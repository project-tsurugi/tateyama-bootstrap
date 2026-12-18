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
#include "test_root.h"

#include "tateyama/monitor/monitor.h"

namespace tateyama::testing {

// tsurugi-issues#1709: string values written by the monitor must be escaped as JSON strings
class monitor_escape_test : public ::testing::Test {
public:
    virtual void SetUp() {
        monitor_ = std::make_unique<tateyama::monitor::monitor>(ss_);
    }

    virtual void TearDown() {
    }

protected:
    std::stringstream ss_{};
    std::unique_ptr<tateyama::monitor::monitor> monitor_{};

    // each line must be a JSON object; returns the one data line
    boost::property_tree::ptree data_line() {
        std::string result = ss_.str();
        std::cout << result << std::flush;
        std::vector<boost::property_tree::ptree> lines{};
        std::stringstream all{result};
        std::string line;
        while (std::getline(all, line)) {
            EXPECT_TRUE(validate_json_regular(line)) << line;
            std::stringstream ls{line};
            boost::property_tree::ptree pt;
            boost::property_tree::read_json(ls, pt);
            lines.emplace_back(pt);
        }
        EXPECT_EQ(1, lines.size());
        return lines.at(0);
    }
};

// a value containing every character that needs escaping, and multi-byte UTF-8 characters
static const std::string tricky = std::string("lab\"el\\x/ \b\f\n\r\t") + '\x01' + '\x1f' + '\x7f' + "\xe3\x81\x82" "end";  // NOLINT

TEST_F(monitor_escape_test, json_escaped) {
    std::stringstream ss{};
    ss << tateyama::monitor::json_escaped(tricky);
    EXPECT_EQ(std::string(R"(lab\"el\\x/ \b\f\n\r\t\u0001\u001f\u007f)") + "\xe3\x81\x82" "end", ss.str());
}

TEST_F(monitor_escape_test, json_escaped_empty) {
    std::stringstream ss{};
    ss << tateyama::monitor::json_escaped("");
    EXPECT_EQ("", ss.str());
}

TEST_F(monitor_escape_test, session_info) {
    monitor_->session_info("19", tricky, "app\"name", "us\\er", "2026-12-17T01:44:19Z", "ipc", "25\n90");

    auto pt = data_line();
    EXPECT_EQ(":19", pt.get<std::string>("session_id"));
    EXPECT_EQ(tricky, pt.get<std::string>("label"));
    EXPECT_EQ("app\"name", pt.get<std::string>("application"));
    EXPECT_EQ("us\\er", pt.get<std::string>("user"));
    EXPECT_EQ("2026-12-17T01:44:19Z", pt.get<std::string>("start_at"));
    EXPECT_EQ("ipc", pt.get<std::string>("connection_type"));
    EXPECT_EQ("25\n90", pt.get<std::string>("connection_info"));
}

TEST_F(monitor_escape_test, config_item) {
    monitor_->config_item("authentication", "url", "http://localhost:8080/ha\"rinoki");

    auto pt = data_line();
    EXPECT_EQ("authentication", pt.get<std::string>("section"));
    EXPECT_EQ("url", pt.get<std::string>("key"));
    EXPECT_EQ("http://localhost:8080/ha\"rinoki", pt.get<std::string>("value"));
}

TEST_F(monitor_escape_test, config_item_tricky) {
    monitor_->config_item("sec\"tion", "ke\\y", tricky);

    auto pt = data_line();
    EXPECT_EQ("sec\"tion", pt.get<std::string>("section"));
    EXPECT_EQ("ke\\y", pt.get<std::string>("key"));
    EXPECT_EQ(tricky, pt.get<std::string>("value"));
}

TEST_F(monitor_escape_test, request_extract_sql) {
    std::optional<std::string> transaction_id{"TID-\"x\""};
    std::optional<std::string> sql{"select \"c\\1\"\n  from t\twhere v = 'a\"b'"};
    monitor_->request_extract_sql(transaction_id, sql);

    auto pt = data_line();
    EXPECT_EQ(transaction_id.value(), pt.get<std::string>("transaction_id"));
    EXPECT_EQ(sql.value(), pt.get<std::string>("sql"));
    EXPECT_EQ("query", pt.get<std::string>("type"));
}

TEST_F(monitor_escape_test, request_payload) {
    monitor_->request_payload(tricky);

    auto pt = data_line();
    EXPECT_EQ(tricky, pt.get<std::string>("payload"));
}

TEST_F(monitor_escape_test, dbstats) {
    monitor_->dbstats(tricky);
    auto pt = data_line();
    EXPECT_EQ(tricky, pt.get<std::string>("metrics"));
}

TEST_F(monitor_escape_test, dbstats_description) {
    monitor_->dbstats_description(tricky);
    auto pt = data_line();
    EXPECT_EQ(tricky, pt.get<std::string>("metrics"));
}

}  // namespace tateyama::testing
