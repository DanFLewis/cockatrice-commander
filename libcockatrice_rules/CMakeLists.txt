set(HEADERS libcockatrice/rules/card_script.h libcockatrice/rules/card_script_library.h
            libcockatrice/rules/replacement_spec.h libcockatrice/rules/script_support.h
            libcockatrice/rules/target_spec.h
            libcockatrice/rules/valid_selector.h
)

add_library(
  libcockatrice_rules STATIC ${HEADERS} libcockatrice/rules/card_script.cpp
                             libcockatrice/rules/card_script_library.cpp libcockatrice/rules/replacement_spec.cpp
                             libcockatrice/rules/script_support.cpp
                             libcockatrice/rules/target_spec.cpp libcockatrice/rules/valid_selector.cpp
)

target_include_directories(libcockatrice_rules PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(libcockatrice_rules PUBLIC ${QT_CORE_MODULE})
