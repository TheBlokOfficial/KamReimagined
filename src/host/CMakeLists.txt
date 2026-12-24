kr_add_module(host
        DEPS core data sim ai content net
        SOURCES
        src/controller_set.cpp
        src/host.cpp
        src/input_delay.cpp
        src/lobby_maps.cpp
        src/lobby_room.cpp
        src/map_receiver.cpp
        src/map_sender.cpp
        src/match_starter.cpp
        src/peer_router.cpp
        src/return_vote.cpp
        src/start_snapshot_wire.cpp
        src/turn_inbox.cpp
        src/turn_save.cpp
        src/turn_scheduler.cpp)
