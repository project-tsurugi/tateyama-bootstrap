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

// An example of additional components: a resource that writes its ID and a configuration value to the log.

#include <memory>
#include <string>
#include <string_view>

#include <glog/logging.h>

#include <tateyama/api/configuration.h>
#include <tateyama/framework/component_registrar.h>
#include <tateyama/framework/environment.h>
#include <tateyama/framework/resource.h>

namespace {

using namespace tateyama::framework;

class example_resource : public resource {
public:
    // an ID for this example (additional components use IDs larger than component::max_system_reserved_id)
    static constexpr id_type tag = 10000;

    [[nodiscard]] id_type id() const noexcept override { return tag; }

    bool setup(environment& env) override {
        auto* section = env.configuration()->get_section("example_component");
        if (section == nullptr) {
            LOG(ERROR) << "example_component: missing configuration section [example_component]";
            return false;
        }
        message_ = section->get<std::string>("message").value_or("");
        LOG(INFO) << "example_component: setup, id=" << id() << ", message=" << message_;
        return true;
    }

    bool start(environment&) override {
        LOG(INFO) << "example_component: start, id=" << id() << ", message=" << message_;
        return true;
    }

    bool shutdown(environment&) override {
        LOG(INFO) << "example_component: shutdown, id=" << id();
        return true;
    }

    [[nodiscard]] std::string_view label() const noexcept override { return "example_component"; }

private:
    std::string message_{};
};

} // namespace

// the entry function is exported by its declaration in component_registrar.h, even with hidden visibility
extern "C" void tateyama_register_components(tateyama::framework::component_registrar& registrar) {
    registrar.add_resource(std::make_shared<example_resource>());
}
