cmake_minimum_required(VERSION 3.30)
project(job LANGUAGES CXX)

include(cmake/DetriDependencies.cmake)

add_library(detri_job STATIC)
add_library(detri::job ALIAS detri_job)

set_target_properties(detri_job PROPERTIES
    CXX_STANDARD 26
    CXX_EXTENSIONS OFF
    LINKER_LANGUAGE CXX
)

detri_resolve_dependency(
    TARGET Taskflow::Taskflow
    PACKAGE Taskflow
    FETCHCONTENT_NAME taskflow
    FETCHCONTENT_DECLARE_ARGS
        GIT_REPOSITORY https://github.com/taskflow/taskflow.git
        GIT_TAG v4.0.0
)

detri_resolve_dependency(
    TARGET detri::core
    PACKAGE detri_core
    FETCHCONTENT_NAME detri_core
    FETCHCONTENT_DECLARE_ARGS
        GIT_REPOSITORY https://github.com/detri-engine/core.git
        GIT_TAG 045b5ec0f5d14566815b53562885b5958becaf37
)

target_sources(detri_job
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS src
        FILES
            src/detri/flecs_executor.hpp
            src/detri/job_exceptions.hpp
    PRIVATE
        src/detri/flecs_executor.cpp
)

target_link_libraries(detri_job PRIVATE Taskflow::Taskflow detri::core)