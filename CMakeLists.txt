# Add the Kyria status behaviour to the dongle build only.
if(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
  if(CONFIG_ZMK_BEHAVIOR_KYRIA_STATUS OR CONFIG_KYRIA_DIAGNOSTIC OR CONFIG_KYRIA_REPLAY)
    # The reusable ZMK workflow checks out this repository as an extra module.
    # Use its CI ref and SHA, not the separately checked-out ZMK repository.
    set(KYRIA_BRANCH "$ENV{GITHUB_REF_NAME}")
    set(KYRIA_COMMIT "$ENV{GITHUB_SHA}")
    if(KYRIA_BRANCH STREQUAL "" OR KYRIA_COMMIT STREQUAL "")
      find_program(KYRIA_GIT git)
      if(KYRIA_GIT)
        execute_process(COMMAND "${KYRIA_GIT}" rev-parse --abbrev-ref HEAD
          WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
          OUTPUT_VARIABLE KYRIA_BRANCH OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
        execute_process(COMMAND "${KYRIA_GIT}" rev-parse HEAD
          WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
          OUTPUT_VARIABLE KYRIA_COMMIT OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
      endif()
    endif()
    if(KYRIA_BRANCH STREQUAL "")
      set(KYRIA_BRANCH "unknown")
    endif()
    if(KYRIA_COMMIT STREQUAL "")
      set(KYRIA_COMMIT "unknown")
    endif()
    string(SUBSTRING "${KYRIA_COMMIT}" 0 7 KYRIA_COMMIT)
    # Melbourne local time, including AEST/AEDT via the host timezone database.
    if(NOT EXISTS "/usr/share/zoneinfo/Australia/Melbourne")
      message(FATAL_ERROR "Kyria build requires Australia/Melbourne timezone data")
    endif()
    if(DEFINED ENV{TZ})
      set(KYRIA_PREVIOUS_TZ "$ENV{TZ}")
      set(KYRIA_HAD_TZ TRUE)
    else()
      set(KYRIA_HAD_TZ FALSE)
    endif()
    set(ENV{TZ} "Australia/Melbourne")
    string(TIMESTAMP KYRIA_BUILT "%Y-%m-%d %H:%M")
    if(KYRIA_HAD_TZ)
      set(ENV{TZ} "${KYRIA_PREVIOUS_TZ}")
    else()
      unset(ENV{TZ})
    endif()

    # The diagnostic uses an English/US HID map, so replace non-ASCII
    # ref characters and escape the C string delimiters.
    string(REGEX REPLACE "[^ -~]" "?" KYRIA_BRANCH "${KYRIA_BRANCH}")
    string(REPLACE "\\" "\\\\" KYRIA_BRANCH "${KYRIA_BRANCH}")
    string(REPLACE "\"" "\\\"" KYRIA_BRANCH "${KYRIA_BRANCH}")
    file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/kyria_build_info.h"
      CONTENT [=[
#pragma once
#define KYRIA_BUILD_BRANCH "@KYRIA_BRANCH@"
#define KYRIA_BUILD_COMMIT "@KYRIA_COMMIT@"
#define KYRIA_BUILD_TIME "@KYRIA_BUILT@"
]=] @ONLY)
    target_include_directories(app PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
    target_sources_ifdef(CONFIG_ZMK_BEHAVIOR_KYRIA_STATUS app PRIVATE src/behavior_kyria_status.c src/kyria_status.c src/kyria_text.c)
  endif()
endif()

if(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
  target_link_options(zephyr_interface INTERFACE -Wl,--wrap=zmk_usb_hid_send_keyboard_report -Wl,--wrap=zmk_usb_hid_send_mouse_report)
  target_sources(app PRIVATE src/kyria_split.c src/kyria_metrics.c)
  if(CONFIG_KYRIA_DIAGNOSTIC)
    target_sources(app PRIVATE src/kyria_diagnostic.c)
    target_link_options(zephyr_interface INTERFACE
      -Wl,--wrap=zmk_usb_is_hid_ready -Wl,--wrap=hid_int_ep_write)
    set_property(GLOBAL APPEND PROPERTY extra_post_build_commands
      COMMAND "${PYTHON_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/diagnostic_link.py"
        "${CMAKE_NM}" "${ZEPHYR_BINARY_DIR}/${CONFIG_KERNEL_BIN_NAME}.elf")
  else()
    target_sources(app PRIVATE src/kyria_input.c src/behavior_kyria_zoom.c
      src/kyria_modes.c src/behavior_kyria_mode.c)
  endif()
endif()

# Encoder mode and rotation drivers live on the central dongle only.
if(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
  target_include_directories(app PRIVATE "${APPLICATION_SOURCE_DIR}/src/behaviors")
  target_sources_ifdef(CONFIG_ZMK_BEHAVIOR_KYRIA_ENCODER app PRIVATE
    src/behavior_kyria_encoder_mode.c
    src/behavior_kyria_encoder_action.c)
endif()

# EM06 HID host, built on the central dongle only.
if(CONFIG_ZMK_BLE_MOUSE_HOST)
  target_include_directories(app PRIVATE include)
  target_sources(app PRIVATE src/em06_host.c
    src/em06_input.c src/em06_battery.c)
  if(NOT CONFIG_KYRIA_DIAGNOSTIC)
    target_sources(app PRIVATE src/behavior_mouse_host_pair.c src/kyria_output.c)
  endif()
endif()

# Preserve standard Zephyr SC bond records in the experimental legacy-HID build.
if(CONFIG_ZMK_BLE_EXTERNAL_HID_LEGACY_PAIRING)
  execute_process(
    COMMAND "${PYTHON_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/patches/zephyr/apply_bond_compat.py"
      "${ZEPHYR_BASE}"
    RESULT_VARIABLE KYRIA_BOND_PATCH_RESULT)
  if(NOT KYRIA_BOND_PATCH_RESULT EQUAL 0)
    message(FATAL_ERROR "Kyria bond compatibility patch failed")
  endif()
endif()

# Correct the pinned upstream Resolution Multiplier path only for the dongle.
if(CONFIG_ZMK_BLE_MOUSE_HOST AND CONFIG_ZMK_POINTING_SMOOTH_SCROLLING)
  execute_process(
    COMMAND "${PYTHON_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/patches/zmk/apply_scroll_resolution.py"
      "${APPLICATION_SOURCE_DIR}"
    RESULT_VARIABLE KYRIA_SCROLL_PATCH_RESULT)
  if(NOT KYRIA_SCROLL_PATCH_RESULT EQUAL 0)
    message(FATAL_ERROR "Kyria smooth scrolling patch failed")
  endif()
endif()

# Validate the combined transform on every image. Stored Studio overrides are
# migrated before the dongle's ordinary settings load.
target_sources(app PRIVATE src/layout_check.c)
if(CONFIG_ZMK_SPLIT_ROLE_CENTRAL AND CONFIG_ZMK_KEYMAP_SETTINGS_STORAGE)
  target_sources(app PRIVATE src/layout_migration.c)
endif()
if(CONFIG_KYRIA_REPLAY)
  target_sources(app PRIVATE src/kyria_replay.c)
  target_link_options(zephyr_interface INTERFACE -Wl,--wrap=usb_enable)
endif()
