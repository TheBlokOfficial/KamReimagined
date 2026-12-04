# Order follows the dependency graph: lower layers first.
# Modules are added here as they gain real code (see docs/architecture/overview.md).
add_subdirectory(core)
add_subdirectory(audio)
add_subdirectory(platform)
add_subdirectory(data)
add_subdirectory(sim)
add_subdirectory(ai)
add_subdirectory(content)
add_subdirectory(render)
add_subdirectory(ui)
add_subdirectory(menu)
add_subdirectory(game)
add_subdirectory(app)
