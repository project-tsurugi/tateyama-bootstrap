add_library(example-component MODULE
    example_component.cpp
)

target_link_libraries(example-component
    PRIVATE ${tateyama_engine}
    PRIVATE glog::glog
)

set_target_properties(example-component
    PROPERTIES
        OUTPUT_NAME "tsurugi-example-component"
        # export only the entry function
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON
        # find the libraries in the same directory, even if the installation directory is moved
        INSTALL_RPATH "\$ORIGIN"
)

if (INSTALL_EXAMPLES)
    install(
        TARGETS
            example-component
        LIBRARY
            DESTINATION lib
            COMPONENT Examples
    )
    install(
        FILES
            example-component.ini
        DESTINATION share/tsurugi/defaults
        COMPONENT Examples
    )
endif()
