set(COMPONENT_NAME "main")
get_filename_component(BADGE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
set(BADGE_BOARD "${BADGE_ROOT}/boards/hispark_badge")
set(CARD_SOURCE ${CMAKE_CURRENT_BINARY_DIR}/card_data.c)
add_custom_command(OUTPUT "${CARD_SOURCE}"
    COMMAND "${Python3_EXECUTABLE}" "${BADGE_ROOT}/tools/card_image.py" "${CARD_SOURCE}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/card.json" "${BADGE_ROOT}/tools/card_image.py"
    VERBATIM)
# FBB 只注册一个 main 组件。主机演练、测试桩和 SDK 副本不进入源文件列表。
set(SOURCES
    ${BADGE_ROOT}/main/app.c
    ${BADGE_BOARD}/io.c
    ${BADGE_ROOT}/drivers/keys.c
    ${BADGE_ROOT}/drivers/gauge.c
    ${BADGE_ROOT}/drivers/epd.c
    ${BADGE_ROOT}/main/panel_task.c
    ${BADGE_ROOT}/radio/radio.c
    ${BADGE_ROOT}/radio/radio_sdk.c
    ${BADGE_ROOT}/radio/card_transfer.c
    ${CARD_SOURCE}
)
set(PRIVATE_HEADER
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
