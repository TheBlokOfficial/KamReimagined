kr_add_module(net
        DEPS core sim
        SOURCES
        src/loopback.cpp
        src/message.cpp)

target_link_libraries(kr_net PRIVATE thirdparty::enet)
