#
# Copyright (c) 2017, Alliance for Open Media. All rights reserved.
#
# This source code is subject to the terms of the BSD 2 Clause License and the
# Alliance for Open Media Patent License 1.0. If the BSD 2 Clause License was
# not distributed with this source code in the LICENSE file, you can obtain it
# at www.aomedia.org/license/software. If the Alliance for Open Media Patent
# License 1.0 was not distributed with this source code in the PATENTS file, you
# can obtain it at www.aomedia.org/license/patent.
#
cmake_minimum_required(VERSION 3.16)

set(REQUIRED_ARGS "AOM_ROOT" "AOM_CONFIG_DIR" "GIT_EXECUTABLE"
                  "PERL_EXECUTABLE")

foreach(arg ${REQUIRED_ARGS})
  if("${${arg}}" STREQUAL "")
    message(FATAL_ERROR "${arg} must not be empty.")
  endif()
endforeach()

include("${AOM_ROOT}/cmake/util.cmake")

set(compiler_id "${COMPILER_ID}")
if("${compiler_id}" STREQUAL "")
  set(compiler_id "unknown")
endif()
set(compiler_version "${COMPILER_VERSION}")
if("${compiler_version}" STREQUAL "")
  set(compiler_version "unknown")
endif()
set(git_commit "unknown")
set(git_commit_date "unknown")

# Generate the version string for this run.
unset(aom_version)
if(EXISTS "${GIT_EXECUTABLE}")
  execute_process(COMMAND ${GIT_EXECUTABLE}
                          --git-dir=${AOM_ROOT}/.git describe
                          --match=v[0-9]*
                  OUTPUT_VARIABLE aom_version
                  ERROR_QUIET
                  RESULT_VARIABLE version_check_result)

  if(${version_check_result} EQUAL 0)
    string(STRIP "${aom_version}" aom_version)

    # Remove the leading 'v' from the version string.
    string(FIND "${aom_version}" "v" v_pos)
    if(${v_pos} EQUAL 0)
      string(SUBSTRING "${aom_version}" 1 -1 aom_version)
    endif()
  else()
    set(aom_version "")
  endif()

  execute_process(COMMAND ${GIT_EXECUTABLE} -C "${AOM_ROOT}" rev-parse --short
                          HEAD
                  OUTPUT_VARIABLE git_commit_out
                  OUTPUT_STRIP_TRAILING_WHITESPACE
                  ERROR_QUIET
                  RESULT_VARIABLE git_commit_res)
  if(${git_commit_res} EQUAL 0 AND NOT "${git_commit_out}" STREQUAL "")
    set(git_commit "${git_commit_out}")
  endif()

  execute_process(COMMAND ${GIT_EXECUTABLE} -C "${AOM_ROOT}" log -1
                          --format=%cs
                  OUTPUT_VARIABLE git_date_out
                  OUTPUT_STRIP_TRAILING_WHITESPACE
                  ERROR_QUIET
                  RESULT_VARIABLE git_date_res)
  if(${git_date_res} EQUAL 0 AND NOT "${git_date_out}" STREQUAL "")
    set(git_commit_date "${git_date_out}")
  endif()
endif()

if("${aom_version}" STREQUAL "")
  set(aom_version "${AOM_ROOT}/CHANGELOG")
endif()

unset(last_aom_version)
set(version_file "${AOM_CONFIG_DIR}/config/aom_version.h")
if(EXISTS "${version_file}")
  extract_version_string("${version_file}" last_aom_version)
  if("${aom_version}" MATCHES "CHANGELOG$")
    set(aom_version "${last_aom_version}")
  endif()
endif()

set(needs_update FALSE)
if(NOT EXISTS "${version_file}")
  set(needs_update TRUE)
elseif(NOT "${aom_version}" STREQUAL "${last_aom_version}")
  set(needs_update TRUE)
else()
  file(READ "${version_file}" version_file_contents)
  string(FIND "${version_file_contents}"
              "#define AOM_COMPILER_ID \"${compiler_id}\"" cid_pos)
  string(FIND "${version_file_contents}"
              "#define AOM_COMPILER_VERSION \"${compiler_version}\"" cver_pos)
  string(FIND "${version_file_contents}"
              "#define AOM_GIT_COMMIT \"${git_commit}\"" gcom_pos)
  string(FIND "${version_file_contents}"
              "#define AOM_GIT_COMMIT_DATE \"${git_commit_date}\"" gdate_pos)
  if(cid_pos EQUAL -1 OR cver_pos EQUAL -1 OR gcom_pos EQUAL -1 OR
     gdate_pos EQUAL -1)
    set(needs_update TRUE)
  endif()
endif()

if(needs_update)
  # TODO(tomfinegan): Perl dependency is unnecessary. CMake can do everything
  # that is done by version.pl on its own (if a bit more verbosely...).
  execute_process(COMMAND ${PERL_EXECUTABLE} "${AOM_ROOT}/cmake/version.pl"
                          --version_data=${aom_version}
                          --version_filename=${version_file}
                          --compiler_id=${compiler_id}
                          --compiler_version=${compiler_version}
                          --git_commit=${git_commit}
                          --git_commit_date=${git_commit_date} VERBATIM)
endif()
