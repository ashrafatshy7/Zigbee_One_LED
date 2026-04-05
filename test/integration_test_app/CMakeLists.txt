cmake_minimum_required(VERSION 3.16)

# Set the path to the root components directory BEFORE project()
set(EXTRA_COMPONENT_DIRS "../../components")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(integration_test_app)
