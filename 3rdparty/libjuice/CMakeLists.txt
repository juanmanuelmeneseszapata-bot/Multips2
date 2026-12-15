# libjuice v1.7.6 (https://github.com/paullouisageneau/libjuice), MPL-2.0. Only include/, src/ and LICENSE are vendored.
# Multips2 uses it for ICE (NAT traversal) in internet netplay. Built without the STUN/TURN server.
add_library(juice STATIC
	src/addr.c
	src/agent.c
	src/base64.c
	src/conn.c
	src/conn_mux.c
	src/conn_poll.c
	src/conn_thread.c
	src/const_time.c
	src/crc32.c
	src/hash.c
	src/hmac.c
	src/ice.c
	src/juice.c
	src/log.c
	src/random.c
	src/server.c
	src/stun.c
	src/tcp.c
	src/timestamp.c
	src/turn.c
	src/udp.c
	include/juice/juice.h
)

target_include_directories(juice PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_include_directories(juice PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include/juice" "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_definitions(juice PUBLIC JUICE_STATIC)
target_compile_definitions(juice PRIVATE NO_SERVER USE_NETTLE=0 $<$<CONFIG:Release>:RELEASE=1>)

find_package(Threads REQUIRED)
target_link_libraries(juice PRIVATE Threads::Threads)

if(WIN32)
	target_compile_definitions(juice PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX _CRT_SECURE_NO_WARNINGS)
	target_link_libraries(juice PUBLIC ws2_32 bcrypt)
endif()

add_library(LibJuice::LibJuice ALIAS juice)
