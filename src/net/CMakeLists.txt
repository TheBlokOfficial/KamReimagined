kr_add_module(net
        DEPS core sim
        SOURCES
        src/beacon.cpp
        src/beacon_codec.cpp
        src/beacon_socket.cpp
        src/enet_library.cpp
        src/enet_transport.cpp
        src/lan_client.cpp
        src/lan_details.cpp
        src/loopback.cpp
        src/message.cpp)

target_link_libraries(kr_net PRIVATE thirdparty::enet iphlpapi)
