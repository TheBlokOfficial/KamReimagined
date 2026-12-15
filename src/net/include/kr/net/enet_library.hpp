#pragma once

namespace kr::net {

    // Owns the process-wide ENet (and socket) initialisation for as long as it lives; create it only where
    // networking is used, because it raises the process timer resolution. One per process is enough, and
    // every EnetTransport must be destroyed before it.
    class EnetLibrary {
    public:
        EnetLibrary();
        ~EnetLibrary();
        EnetLibrary(const EnetLibrary&) = delete;
        EnetLibrary& operator=(const EnetLibrary&) = delete;

        // False when the initialisation failed; no transport can then be created.
        [[nodiscard]] bool ok() const { return m_ok; }

    private:
        bool m_ok;
    };

}
