cmake_minimum_required(VERSION 3.16)

# Every firmware must be signed so that devices only pass on updates that really come from the
# owner of this key. tools/make_key.sh creates it. It is never committed.
if(NOT EXISTS "${CMAKE_CURRENT_LIST_DIR}/keys/update_key.pem")
  message(FATAL_ERROR "No update key. Run tools/make_key.sh once, or copy your saved key to keys/update_key.pem.")
endif()

set(COMPONENTS main)  # and what it needs, nothing else
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(repeat-the-pattern)
