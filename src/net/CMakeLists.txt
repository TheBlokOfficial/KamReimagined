kr_add_module(net
        DEPS core sim
        SOURCES
        src/enet_library.cpp
        src/enet_transport.cpp
        src/loopback.cpp
        src/message.cpp)

target_link_libraries(kr_net PRIVATE thirdparty::enet)
