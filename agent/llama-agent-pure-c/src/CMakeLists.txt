# Pure C Agent - zero C++ dependencies
set(C_TARGET agent-c-core)

add_library(${C_TARGET} STATIC json.c tools.c skills.c agent.c ui/oumia_page.c)
target_include_directories(${C_TARGET} PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/ui ${CMAKE_SOURCE_DIR}/include)
target_link_libraries(${C_TARGET} PUBLIC llama)
set_target_properties(${C_TARGET} PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON)

set(C_CLI agent-c-cli)
add_executable(${C_CLI} main.c)
target_link_libraries(${C_CLI} PRIVATE ${C_TARGET})
set_target_properties(${C_CLI} PROPERTIES C_STANDARD 11)

set(C_SRV agent-c-server)
add_executable(${C_SRV} server.c)
target_link_libraries(${C_SRV} PRIVATE ${C_TARGET} Threads::Threads)
set_target_properties(${C_SRV} PROPERTIES C_STANDARD 11)

if(LLAMA_TOOLS_INSTALL)
    install(TARGETS ${C_CLI} ${C_SRV} RUNTIME)
endif()
