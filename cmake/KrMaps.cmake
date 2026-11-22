# Copies the maps listed in assets_src/maps.json from the KaM Remake installation into Maps/<name>/ next to the
# executable, at configure time. The maps are game data of the installation, never committed.
#
# kr_copy_maps(<target-dir>) copies into <target-dir>/Maps.

set(KR_KAM_REMAKE_DIR "$ENV{KR_KAM_REMAKE_DIR}" CACHE PATH "KaM Remake installation the shipped maps are copied from")
# A build directory first configured without the variable keeps an empty cache entry; take the environment on a later
# configure instead of staying empty for good (CLion profiles often lack the variable the run configuration has).
if (NOT KR_KAM_REMAKE_DIR AND DEFINED ENV{KR_KAM_REMAKE_DIR})
    set_property(CACHE KR_KAM_REMAKE_DIR PROPERTY VALUE "$ENV{KR_KAM_REMAKE_DIR}")
endif ()

function(kr_copy_maps target_dir)
    set(maps_json "${PROJECT_SOURCE_DIR}/assets_src/maps.json")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${maps_json}")
    set(maps_output "${target_dir}/Maps")
    file(MAKE_DIRECTORY "${maps_output}")

    if (NOT KR_KAM_REMAKE_DIR OR NOT IS_DIRECTORY "${KR_KAM_REMAKE_DIR}/Maps")
        message(WARNING "KR_KAM_REMAKE_DIR is not set to a KaM Remake installation: Maps/ stays empty")
        return()
    endif ()

    file(READ "${maps_json}" maps_text)
    string(JSON map_count LENGTH "${maps_text}" maps)
    math(EXPR last_index "${map_count} - 1")
    foreach (index RANGE ${last_index})
        string(JSON map_name GET "${maps_text}" maps ${index})
        set(map_source "${KR_KAM_REMAKE_DIR}/Maps/${map_name}")
        if (NOT IS_DIRECTORY "${map_source}")
            message(WARNING "Map '${map_name}' listed in maps.json is missing from ${KR_KAM_REMAKE_DIR}/Maps")
            continue()
        endif ()
        file(GLOB map_files "${map_source}/*.dat" "${map_source}/*.map" "${map_source}/*.txt" "${map_source}/*.libx")
        file(COPY ${map_files} DESTINATION "${maps_output}/${map_name}")
    endforeach ()
endfunction()
