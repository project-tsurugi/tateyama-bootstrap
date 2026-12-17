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
#include <memory>
#include <string>
#include <exception>
#include <iostream>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <filesystem>

#define BOOST_BIND_GLOBAL_PLACEHOLDERS  // to retain the current behavior
#include <boost/property_tree/json_parser.hpp>  // for printing out the configuration

#include <gflags/gflags.h>
#include <glog/logging.h>

#include <tateyama/framework/server.h>
#include <tateyama/framework/additional_components.h>
#include <tateyama/status/resource/bridge.h>
#include <tateyama/diagnostic/resource/diagnostic_resource.h>

#include <jogasaki/api/service/bridge.h>
#include <jogasaki/api/resource/bridge.h>

#include <jogasaki/api/kvsservice/service.h>
#include <jogasaki/api/kvsservice/resource.h>
#include <jogasaki/api.h>

#include "tateyama/process/proc_mutex.h"
#include "tateyama/configuration/bootstrap_configuration.h"
#include "tateyama/configuration/additional_libraries.h"
#include "tateyama/process/base_path.h"
#include "tateyama/tgctl/runtime_error.h"
#include "server.h"
#include "utils.h"
#include "logging.h"
#include "glog_helper.h"
#ifdef ENABLE_ALTIMETER
#include <altimeter/logger.h>
#include "tateyama/altimeter/altimeter_helper.h"
#endif

DEFINE_string(conf, "", "the configuration file");  // NOLINT
DEFINE_string(location, "./db", "database location on file system");  // NOLINT
DEFINE_bool(load, false, "Database contents are loaded from the location just after boot");  // NOLINT
DEFINE_bool(tpch, false, "Database will be set up for tpc-h benchmark");  // NOLINT
DEFINE_bool(maintenance_server, false, "invoke in maintenance_server mode");  // NOLINT
DEFINE_bool(maintenance_standalone, false, "invoke in maintenance_standalone mode");  // NOLINT  not used here
DEFINE_bool(quiesce, false, "invoke in quiesce mode");  // NOLINT
DEFINE_string(label, "", "message used in quiesce mode");  // NOLINT  dummy
DEFINE_string(monitor, "", "the file name to which monitoring info. is to be output");  // NOLINT  dummy
DEFINE_bool(force, false, "an option for tgctl, do not use here");  // NOLINT  dummy
DEFINE_bool(no_keep_backup, false, "an option for tgctl, do not use here");  // NOLINT  dummy
DEFINE_bool(keep_backup, true, "an option for tgctl, do not use here");  // NOLINT  dummy obsolete
DEFINE_string(start_mode, "", "start mode, only force is valid");  // NOLINT  dummy

namespace tateyama::server {

// should be in sync one in ipc_provider/steram_provider
struct endpoint_context {
    std::unordered_map<std::string, std::string> options_{};
};

// for diagnostic resource
static std::shared_ptr<tateyama::diagnostic::resource::diagnostic_resource> diagnostic_resource_body{};  // NOLINT
static void sighup_handler([[maybe_unused]] int sig) {
    if (diagnostic_resource_body) {
        diagnostic_resource_body->print_diagnostics(std::cerr);
    }
}

static int backend_main(int argc, char **argv) {
    // command arguments
    gflags::SetUsageMessage("tateyama database server");
    gflags::ParseCommandLineFlags(&argc, &argv, true);

    // configuration
    auto bst_conf = configuration::bootstrap_configuration::create_bootstrap_configuration(FLAGS_conf);
    if (!bst_conf.valid()) {
        LOG(ERROR) << "error in create_bootstrap_configuration";
        exit(1);
    }
    std::shared_ptr<tateyama::api::configuration::whole> conf{};
    try {
        conf = bst_conf.get_configuration();
        if (conf == nullptr) {
            LOG(ERROR) << "error in create_configuration";
            exit(1);
        }
        setup_glog(conf.get());
    } catch (std::runtime_error& e) {
        LOG(ERROR) << e.what();
        exit(1);
    }
#ifdef ENABLE_ALTIMETER
    auto altimeter_object = std::make_unique<tateyama::altimeter::altimeter_helper>(conf.get());
    bool altimeter_wellness = true;
    try {
        altimeter_object->start();
    } catch (std::exception &ex) {
        altimeter_wellness = false;
        LOG(WARNING) << "failed to initialize altimeter, cause is `" << ex.what() << "'";
    }
#endif
    try {
        std::ostringstream oss;
        boost::property_tree::json_parser::write_json(oss, conf->get_ptree());
        LOG(INFO) << "==== configuration begin ====";
        LOG(INFO) << oss.str();
        LOG(INFO) << "==== configuration end ====";
    } catch (boost::property_tree::json_parser_error& e) {
        LOG(ERROR) << e.what();
        exit(1);
    }

    // process mutex
    auto mutex_file = bst_conf.lock_file();
    // output configuration to be used
    LOG(INFO) << system_config_prefix
              << "pid_directory: " << mutex_file.parent_path().string() << ", "
              << "location of pid file.";
    std::unique_ptr<process::proc_mutex> mutex{};
    try {
        mutex = std::make_unique<process::proc_mutex>(mutex_file);
        mutex->lock();
    } catch (tgctl::runtime_error& e) {
        LOG(ERROR) << e.what() << ": " << mutex_file.string();
        exit(1);
    }

    // obsolete
    bool tpch_mode = false;
    if (FLAGS_load) {
        tpch_mode = false;
        if (FLAGS_tpch) {
            tpch_mode = true;
        }
    }

    framework::boot_mode mode{};
    if (FLAGS_maintenance_server) {
        mode = framework::boot_mode::maintenance_server;
        FLAGS_load = false;
    } else if (FLAGS_quiesce) {
        mode = framework::boot_mode::quiescent_server;
        FLAGS_load = false;
    } else {
        mode = framework::boot_mode::database_server;
    }
    framework::server tgsv{mode, conf};
    framework::add_core_components(tgsv);
    tgsv.add_resource(std::make_shared<jogasaki::api::resource::bridge>());
    auto sqlsvc = std::make_shared<jogasaki::api::service::bridge>();
    tgsv.add_service(sqlsvc);

    tgsv.add_resource(std::make_shared<jogasaki::api::kvsservice::resource>());
    tgsv.add_service(std::make_shared<jogasaki::api::kvsservice::service>());

    // additional components
    try {
        auto library_directory = std::filesystem::path(process::get_base_path().string()) / configuration::ADDITIONAL_LIBRARY_DIRECTORY;
        auto libraries = configuration::additional_libraries(bst_conf.defaults(), *conf, library_directory);
        framework::add_additional_components(tgsv, libraries);
    } catch (std::exception const& e) {
        // the loader has logged the library that failed, except for std::bad_alloc; the other errors are reported only here
        LOG(ERROR) << "Starting server failed due to an error in loading additional components: " << e.what();
        exit(1);
    } catch (...) {
        // the loader has logged the library that failed
        LOG(ERROR) << "Starting server failed due to an error in loading additional components: unknown exception";
        exit(1);
    }

    // status_info
    auto status_info = tgsv.find_resource<tateyama::status_info::resource::bridge>();

    if (!tgsv.setup()) {
        status_info->whole(tateyama::status_info::state::boot_error);
        // detailed message must have been logged in the components where setup error occurs
        LOG(ERROR) << "Starting server failed due to errors in setting up server application framework.";
        exit(1);
    }
#ifdef ENABLE_ALTIMETER
    if (!altimeter_wellness) {
        tgsv.shutdown();
        LOG(ERROR) << "Starting server failed due to an error in initializing altimeter logging subsystem.";
        exit(1);
    }
#endif

    // should do after setup()
    mutex->fill_contents();
    status_info->mutex_file(mutex_file.string());

    // shm mutex
    std::unique_ptr<tateyama::process::shm_mutex> shm_mutex{};
    if (auto database_name_opt = conf->get_section("ipc_endpoint")->get<std::string>("database_name"); database_name_opt) {
        try {
            // cf. ensured that pid_directoy in system section always exists, see src/tateyama/configuration/bootstrap_configuration.cpp
            if (auto d_opt = conf->get_section("system")->get<std::filesystem::path>("pid_directory"); d_opt) {
                shm_mutex = std::make_unique<tateyama::process::shm_mutex>(
                    d_opt.value() / tateyama::process::shm_mutex::lock_file_name(database_name_opt.value())
                );
            }
        } catch (tgctl::runtime_error &ex) {
            status_info->whole(tateyama::status_info::state::boot_error);
            LOG(ERROR) << "A tsurugidb process is already running using the same database name (" << database_name_opt.value() << ")";
            tgsv.shutdown();
            exit(1);
        }
    } // when database_name in ipc_endpointipc section doex not exist, ipc_endpoint is inactive. Thus this check is unnecessary.

    auto* tgdb = sqlsvc->database();
    if (tgdb) {
        if (tpch_mode) {
            tgdb->config()->prepare_analytics_benchmark_tables(true);
        }
    }
    status_info->whole(tateyama::status_info::state::ready);

    if (!tgsv.start()) {
        status_info->whole(tateyama::status_info::state::boot_error);
        // detailed message must have been logged in the components where start error occurs
        LOG(ERROR) << "Starting server failed due to errors in starting server application framework.";
        tgsv.shutdown();
        exit(1);
    }

    // diagnostic
    diagnostic_resource_body = tgsv.find_resource<tateyama::diagnostic::resource::diagnostic_resource>();
    diagnostic_resource_body->add_print_callback("sharksfin", sharksfin::print_diagnostics);
    if (signal(SIGHUP, sighup_handler) == SIG_ERR) {  // NOLINT  #define SIG_ERR  ((__sighandler_t) -1) in a system header file
        LOG(ERROR) << "cannot register signal handler";
    }

    if (FLAGS_load) {
        if (tpch_mode) {
            // load tpc-h tables
            LOG(INFO) << "TPC-H data load begin";
            try {
                jogasaki::utils::load_tpch(*tgdb, FLAGS_location);
            } catch (std::exception& e) {
                LOG(ERROR) << " [" << __FILE__ << ":" <<  __LINE__ << "] " << e.what();
                std::abort();
            }
            LOG(INFO) << "TPC-H data load end";
        }
    }

    status_info->whole(tateyama::status_info::state::activated);
    LOG(INFO) << "database started";

    // wait for a shutdown request
    status_info->wait_for_shutdown();
    // termination process
    LOG(INFO) << "exiting";
    status_info->whole(tateyama::status_info::state::deactivating);
    tgsv.shutdown();
#ifdef ENABLE_ALTIMETER
    altimeter_object->shutdown();
#endif
    status_info->whole(tateyama::status_info::state::deactivated);
    return 0;
}

}  // tateyama::server


int main(int argc, char **argv) {
    try {
        return tateyama::server::backend_main(argc, argv);
    } catch (std::runtime_error &err) {
        LOG(WARNING) << "cannot launch tsurugidb as " << err.what();
        return 1;
    } catch (std::exception &ex) {
        LOG(WARNING) << "cannot launch tsurugidb as " << ex.what();
        return 2;
    }
}
