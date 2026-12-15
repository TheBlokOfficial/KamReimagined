#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <kr/net/enet_library.hpp>

#include <enet.h>

namespace kr::net {

    EnetLibrary::EnetLibrary() : m_ok(enet_initialize() == 0) {
    }

    EnetLibrary::~EnetLibrary() {
        if (m_ok) {
            enet_deinitialize();
        }
    }

}
