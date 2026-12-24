set(COMPONENT_NAME "main")
get_filename_component(BADGE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
set(BADGE_BOARD "${BADGE_ROOT}/boards/hispark_badge")
set(LV_ROOT "${BADGE_ROOT}/build/lvgl-c033a98afddd")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${BADGE_ROOT}/third_party/lvgl/lvgl-9.3.0-src.tar.gz" "${BADGE_ROOT}/third_party/lvgl/SHA256"
    "${BADGE_ROOT}/tools/lvgl_source.py")
execute_process(COMMAND "${Python3_EXECUTABLE}" "${BADGE_ROOT}/tools/lvgl_source.py"
    OUTPUT_VARIABLE LV_SOURCES OUTPUT_STRIP_TRAILING_WHITESPACE RESULT_VARIABLE LV_STATUS)
if(NOT LV_STATUS EQUAL 0)
    message(FATAL_ERROR "LVGL source verification failed")
endif()
# Windows 上 FBB 使用映射盘符，Python 返回物理路径。按源列表原路径设置单文件选项。
foreach(lv_source IN LISTS LV_SOURCES)
    if(lv_source MATCHES "/src/misc/cache/class/lv_cache_lru_rb[.]c$")
        set_source_files_properties("${lv_source}" PROPERTIES COMPILE_OPTIONS "-Wno-error=jump-misses-init")
    elseif(lv_source MATCHES "/src/stdlib/builtin/lv_tlsf[.]c$")
        set_source_files_properties("${lv_source}" PROPERTIES COMPILE_OPTIONS "-Wno-error=unused-parameter")
    endif()
endforeach()
set(UI_SOURCE ${CMAKE_CURRENT_BINARY_DIR}/ui_data.c)
add_custom_command(OUTPUT "${UI_SOURCE}"
    COMMAND "${Python3_EXECUTABLE}" "${BADGE_ROOT}/tools/ui_assets.py" "${UI_SOURCE}"
    DEPENDS "${BADGE_ROOT}/tools/ui_assets.py" "${BADGE_ROOT}/tools/card_image.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/card.json"
    VERBATIM)
set(CARD_SOURCE ${CMAKE_CURRENT_BINARY_DIR}/card_data.c)
add_custom_command(OUTPUT "${CARD_SOURCE}"
    COMMAND "${Python3_EXECUTABLE}" "${BADGE_ROOT}/tools/card_image.py" "${CARD_SOURCE}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/card.json" "${BADGE_ROOT}/tools/card_image.py"
    VERBATIM)
# FBB 只注册一个 main 组件。主机演练、测试桩和 SDK 副本不进入源文件列表。
set(SOURCES
    ${LV_SOURCES}
    ${UI_SOURCE}
    ${BADGE_ROOT}/ui/badge_ui.c
    ${BADGE_ROOT}/main/app.c
    ${BADGE_BOARD}/io.c
    ${BADGE_ROOT}/drivers/keys.c
    ${BADGE_ROOT}/drivers/gauge.c
    ${BADGE_ROOT}/drivers/epd.c
    ${BADGE_ROOT}/main/panel_task.c
    ${BADGE_ROOT}/radio/radio.c
    ${BADGE_ROOT}/radio/presence.c
    ${BADGE_ROOT}/radio/radio_sdk.c
    ${BADGE_ROOT}/radio/card_transfer.c
    ${CARD_SOURCE}
)
set(PRIVATE_HEADER
    ${BADGE_ROOT}/ui
    ${LV_ROOT}
    ${FBB_SDK_DIR}/include/middleware/services/bts/sle
    ${BADGE_ROOT}/main
    ${BADGE_ROOT}/drivers
    ${BADGE_ROOT}/radio
    ${BADGE_ROOT}/boards
    ${BADGE_BOARD}
)
set(WHOLE_LINK true)
set(APP_TARGETS "ws53_liteos_app")
set(MAIN_COMPONENT true)
set(BUILD_AS_OBJ false)
build_component()
