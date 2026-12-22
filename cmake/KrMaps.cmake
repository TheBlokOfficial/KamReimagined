# Copies the maps listed in assets_src/maps.json from the KaM Remake installation into Maps/<name>/ next to the
# executable, at configure time. The maps are game data of the installation, never committed.
#
# kr_copy_maps(<target-dir>) copies into <target-dir>/Maps; kr_copy_mp_maps does the same for the multiplayer maps.

set(KR_KAM_REMAKE_DIR "$ENV{KR_KAM_REMAKE_DIR}" CACHE PATH "KaM Remake installation the shipped maps are copied from")
# A build directory first configured without the variable keeps an empty cache entry; take the environment on a later
# configure instead of staying empty for good.
if (NOT KR_KAM_REMAKE_DIR AND DEFINED ENV{KR_KAM_REMAKE_DIR})
    set_property(CACHE KR_KAM_REMAKE_DIR PROPERTY VALUE "$ENV{KR_KAM_REMAKE_DIR}")
endif ()

function(kr_copy_maps target_dir)
    kr_copy_map_folder("${target_dir}" maps.json Maps)
endfunction()

# kr_copy_mp_maps(<target-dir>) copies the multiplayer maps listed in assets_src/maps_mp.json from the installation's
# MapsMP/ into <target-dir>/MapsMP. A .script is never copied: the shipped MP maps are the ones without one.
function(kr_copy_mp_maps target_dir)
    kr_copy_map_folder("${target_dir}" maps_mp.json MapsMP)
endfunction()

# The map files (.dat .map .txt .libx .krmap .krlayers) of each folder name in the "maps" array of assets_src/<list>, from the
# installation's <folder>/ into <target-dir>/<folder>/.
function(kr_copy_map_folder target_dir list folder)
    set(maps_json "${PROJECT_SOURCE_DIR}/assets_src/${list}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${maps_json}")
    set(maps_output "${target_dir}/${folder}")
    file(MAKE_DIRECTORY "${maps_output}")

    if (NOT KR_KAM_REMAKE_DIR OR NOT IS_DIRECTORY "${KR_KAM_REMAKE_DIR}/${folder}")
        message(WARNING "KR_KAM_REMAKE_DIR is not set to a KaM Remake installation: ${folder}/ stays empty")
        return()
    endif ()

    file(READ "${maps_json}" maps_text)
    string(JSON map_count LENGTH "${maps_text}" maps)
    math(EXPR last_index "${map_count} - 1")
    foreach (index RANGE ${last_index})
        string(JSON map_name GET "${maps_text}" maps ${index})
        set(map_source "${KR_KAM_REMAKE_DIR}/${folder}/${map_name}")
        if (NOT IS_DIRECTORY "${map_source}")
            message(WARNING "Map '${map_name}' listed in ${list} is missing from ${KR_KAM_REMAKE_DIR}/${folder}")
            continue()
        endif ()
        file(GLOB map_files "${map_source}/*.dat" "${map_source}/*.map" "${map_source}/*.txt" "${map_source}/*.libx"
                "${map_source}/*.krmap" "${map_source}/*.krlayers")
        file(COPY ${map_files} DESTINATION "${maps_output}/${map_name}")
    endforeach ()
endfunction()

# kr_copy_campaigns(<target-dir>) copies the whole folders listed in assets_src/campaigns.json (info.cmp, images.rxx,
# libx, mission folders) from the installation's Campaigns/ into <target-dir>/Campaigns.
function(kr_copy_campaigns target_dir)
    set(campaigns_json "${PROJECT_SOURCE_DIR}/assets_src/campaigns.json")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${campaigns_json}")
    set(campaigns_output "${target_dir}/Campaigns")
    file(MAKE_DIRECTORY "${campaigns_output}")

    if (NOT KR_KAM_REMAKE_DIR OR NOT IS_DIRECTORY "${KR_KAM_REMAKE_DIR}/Campaigns")
        message(WARNING "KR_KAM_REMAKE_DIR is not set to a KaM Remake installation: Campaigns/ stays empty")
        return()
    endif ()

    file(READ "${campaigns_json}" campaigns_text)
    string(JSON campaign_count LENGTH "${campaigns_text}" campaigns)
    math(EXPR last_index "${campaign_count} - 1")
    foreach (index RANGE ${last_index})
        string(JSON campaign_name GET "${campaigns_text}" campaigns ${index})
        set(campaign_source "${KR_KAM_REMAKE_DIR}/Campaigns/${campaign_name}")
        if (NOT IS_DIRECTORY "${campaign_source}")
            message(WARNING "Campaign '${campaign_name}' listed in campaigns.json is missing from ${KR_KAM_REMAKE_DIR}/Campaigns")
            continue()
        endif ()
        file(COPY "${campaign_source}" DESTINATION "${campaigns_output}")
    endforeach ()
endfunction()
