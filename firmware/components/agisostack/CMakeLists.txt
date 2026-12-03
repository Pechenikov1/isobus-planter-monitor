# AgIsoStack++ (MIT) като ESP-IDF компонент.
# Изходният код се тегли с tools/setup_agisostack.sh в папка AgIsoStack-plus-plus (фиксирана версия).
set(AGISO_DIR "${CMAKE_CURRENT_LIST_DIR}/AgIsoStack-plus-plus")

if(NOT EXISTS "${AGISO_DIR}/isobus/src")
  message(FATAL_ERROR
    "AgIsoStack++ липсва в ${AGISO_DIR}.\n"
    "Пуснете от корена на проекта:  ./tools/setup_agisostack.sh")
endif()

file(GLOB AGISO_ISOBUS_SRC "${AGISO_DIR}/isobus/src/*.cpp")
file(GLOB AGISO_UTILITY_SRC "${AGISO_DIR}/utility/src/*.cpp")

idf_component_register(
  SRCS ${AGISO_ISOBUS_SRC}
       ${AGISO_UTILITY_SRC}
       "${AGISO_DIR}/hardware_integration/src/can_hardware_interface.cpp"
       "${AGISO_DIR}/hardware_integration/src/twai_plugin.cpp"
  INCLUDE_DIRS "${AGISO_DIR}/isobus/include"
               "${AGISO_DIR}/utility/include"
               "${AGISO_DIR}/hardware_integration/include"
  REQUIRES driver pthread esp_timer)

# Предупрежденията на библиотеката не са грешки за нашия проект
target_compile_options(${COMPONENT_LIB} PRIVATE
  -Wno-error
  -Wno-missing-field-initializers
  -Wno-unused-parameter
  -Wno-unused-variable
  -Wno-format)
