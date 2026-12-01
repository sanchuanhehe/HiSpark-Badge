set(COMPONENT_NAME "main")
set(CARD_SOURCE ${CMAKE_CURRENT_BINARY_DIR}/card_data.c)
add_custom_command(OUTPUT "${CARD_SOURCE}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/card_image.py" "${CARD_SOURCE}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/card.json" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/card_image.py"
    VERBATIM)
set(SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/app.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../boards/hispark_badge/io.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../drivers/keys.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../drivers/gauge.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../drivers/epd.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../drivers/panel_task.c
    ${CMAKE_CURRENT_SOURCE_DIR}/radio.c
    ${CMAKE_CURRENT_SOURCE_DIR}/radio_sdk.c
    ${CMAKE_CURRENT_SOURCE_DIR}/card_transfer.c
    ${CARD_SOURCE}
    ${CMAKE_CURRENT_SOURCE_DIR}/exchange.c
)
set(PRIVATE_HEADER
    ${FBB_SDK_DIR}/include/middleware/services/bts/sle
    ${CMAKE_CURRENT_SOURCE_DIR}/../drivers
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../boards/hispark_badge
)
set(WHOLE_LINK true)
set(APP_TARGETS "ws53_liteos_app")
set(MAIN_COMPONENT true)
set(BUILD_AS_OBJ false)
build_component()
