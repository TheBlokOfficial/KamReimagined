#pragma once

#include <kr/content/original_map.hpp>

#include <catch2/catch_tostring.hpp>

#include <string>

// Every test file comparing PopulateFailures includes this: a specialization seen by only some of them would
// clash with the primary template the others instantiate, and the linker would keep either.
template <> struct Catch::StringMaker<kr::content::PopulateFailures> {
    static std::string convert(const kr::content::PopulateFailures& f) {
        return "{houses " + std::to_string(f.houses) + ", fields " + std::to_string(f.fields) + ", units " +
               std::to_string(f.units) + ", groups " + std::to_string(f.groups) + ", groupOrders " +
               std::to_string(f.groupOrders) + "}";
    }
};
