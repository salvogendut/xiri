cmake_minimum_required(VERSION 3.19)
project(xiri_donor C)

set(NETBSD_SRC "" CACHE PATH "NetBSD-xiri source checkout")
set(xfs "${NETBSD_SRC}/external/gpl2/xfs")
include(FetchContent)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
FetchContent_Declare(libchdr GIT_REPOSITORY https://github.com/rtissera/libchdr.git
  GIT_TAG 93d8c239ff0d4e8d7722985992649fce12d2463b)
FetchContent_MakeAvailable(libchdr)

add_executable(xiri-donor-read donor-read.c)
target_compile_features(xiri-donor-read PRIVATE c_std_11)
target_include_directories(xiri-donor-read PRIVATE "${xfs}/include")
target_include_directories(xiri-donor-read SYSTEM PRIVATE "${xfs}/dist")
foreach(unit xfs_sb xfs_probe xfs_cksum xfs_io xfs_ag xfs_read_log xfs_read_btree
    xfs_read_inode xfs_read_file xfs_read_symlink xfs_read_directory
    xfs_read_dir_index xfs_lookup_path)
  target_sources(xiri-donor-read PRIVATE "${xfs}/netbsd/${unit}.c")
endforeach()
target_link_libraries(xiri-donor-read PRIVATE chdr-static)

add_executable(xiri-cd-read cd-read.c)
target_compile_features(xiri-cd-read PRIVATE c_std_11)
target_compile_options(xiri-cd-read PRIVATE -O2 -Wall -Wextra -Werror)
target_link_options(xiri-cd-read PRIVATE -s)
target_link_libraries(xiri-cd-read PRIVATE archive)

set(signatures "")
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/read-cds.sh" cd_reader)
foreach(release 6.5.22f 6.5.30f)
  # Ship record locations and digests only. The guest supplies the media.
  set(cd_plan "${CMAKE_CURRENT_SOURCE_DIR}/plans/${release}.cds")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${cd_plan}")
  file(SHA256 "${cd_plan}" cd_hash)
  string(FIND "${cd_reader}" "${release}.cds) expected=${cd_hash} ;;" pin)
  if(pin EQUAL -1)
    message(FATAL_ERROR "Unrecognized CD profile ${cd_plan}")
  endif()
  install(FILES "${cd_plan}" DESTINATION share/xiri/plans)
  set(profile "${CMAKE_CURRENT_SOURCE_DIR}/../../profiles/irix-${release}-v1.json")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${profile}")
  file(READ "${profile}" contents)
  string(JSON sh GET "${contents}" paths "/sbin/sh" sha256)
  string(JSON wm GET "${contents}" paths "/usr/bin/X11/4Dwm" sha256)
  string(APPEND signatures "${release} ${sh} ${wm}\n")
endforeach()
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/donor-signatures" "${signatures}")
install(TARGETS xiri-donor-read xiri-cd-read RUNTIME DESTINATION libexec/xiri)
install(PROGRAMS read-cds.sh build-cd-filetypes.sh DESTINATION libexec/xiri)
install(PROGRAMS xiriprep DESTINATION sbin)
install(DIRECTORY plans DESTINATION share/xiri FILES_MATCHING PATTERN "*.plan" PATTERN "*.audio" PATTERN "*.video" PATTERN "*.recorder" PATTERN "*.fonts")
find_package(Git REQUIRED)
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/plans")
foreach(profile 6.5.22f-ip28 6.5.30f-ip30 6.5.22m)
  string(REGEX REPLACE "-.*" "" release "${profile}")
  if(profile STREQUAL "6.5.22m")
    set(release "6.5.22f")
  endif()
  set(base "${CMAKE_CURRENT_SOURCE_DIR}/plans/${release}.plan")
  set(delta "${CMAKE_CURRENT_SOURCE_DIR}/plans/${profile}.patch")
  set(plan "${CMAKE_CURRENT_BINARY_DIR}/plans/${profile}.plan")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${base}" "${delta}")
  configure_file("${base}" "${plan}" COPYONLY)
  execute_process(COMMAND "${CMAKE_COMMAND}" -E env "GIT_CEILING_DIRECTORIES=${CMAKE_CURRENT_BINARY_DIR}"
    "${GIT_EXECUTABLE}" apply -p0 "${delta}" WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/plans"
    COMMAND_ERROR_IS_FATAL ANY)
  install(FILES "${plan}" DESTINATION share/xiri/plans)
endforeach()
install(PROGRAMS install-shared.sh install-supplement.sh select-desktop.sh ../../scripts/setup-xiri-user.sh DESTINATION libexec/xiri)
install(PROGRAMS install-supplement.sh DESTINATION libexec/xiri RENAME install-audio.sh)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/donor-signatures" DESTINATION share/xiri)

# Carry the reader's corresponding source and the codec notices with the binary.
set(bundle "${CMAKE_CURRENT_BINARY_DIR}/sources")
file(MAKE_DIRECTORY "${bundle}/xiri/packaging/xiriprep" "${bundle}/xiri/profiles")
file(COPY "${xfs}" DESTINATION "${bundle}/NetBSD-xiri/external/gpl2")
file(COPY "${libchdr_SOURCE_DIR}/" DESTINATION "${bundle}/libchdr" PATTERN ".git" EXCLUDE)
set(prep_sources CMakeLists.txt donor-read.c cd-read.c read-cds.sh build-cd-filetypes.sh
  xiriprep select-desktop.sh install-shared.sh install-supplement.sh)
file(COPY ${prep_sources} DESTINATION "${bundle}/xiri/packaging/xiriprep")
# Use the same SGI history and authorization helpers as the private supplement.
# They run through /bin/sh or are installed by install-entry.sh after import.
foreach(source irix-installer-helpers/setup-native-paths.sh
    irix-installer/prepare-from-cds.sh
    irix-installer/prepare-live-base.sh irix-installer/base-paths irix-installer/install-entry.sh
    irix-installer/software-manager irix-installer/authorize irix-installer/manage
    irix-installer/desktop-artwork.sh)
  install(FILES "../../lab/${source}" DESTINATION libexec/xiri/software)
  configure_file("../../lab/${source}" "${bundle}/xiri/lab/${source}" COPYONLY)
endforeach()
# Only include the known import metadata in the corresponding source.
set(plan_sources plans/6.5.22f.plan plans/6.5.30f.plan plans/6.5.22f.audio plans/6.5.30f.audio
  plans/6.5.22f.video plans/6.5.30f-ip30.video plans/6.5.22f.recorder plans/iris.fonts plans/6.5.22f.cds plans/6.5.30f.cds
  plans/6.5.22f-ip28.patch plans/6.5.30f-ip30.patch plans/6.5.22m.patch)
file(COPY ${plan_sources} DESTINATION "${bundle}/xiri/packaging/xiriprep/plans")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  ${plan_sources} ${prep_sources} ../../scripts/setup-xiri-user.sh)
file(COPY ../../scripts/setup-xiri-user.sh DESTINATION "${bundle}/xiri/scripts")
foreach(release 6.5.22f 6.5.30f)
  file(COPY "../../profiles/irix-${release}-v1.json" DESTINATION "${bundle}/xiri/profiles")
endforeach()
execute_process(COMMAND "${CMAKE_COMMAND}" -E tar czf xiriprep-source.tgz -- sources
  WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}" COMMAND_ERROR_IS_FATAL ANY)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/xiriprep-source.tgz" DESTINATION share/xiri)
