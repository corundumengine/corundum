# Third-party dependencies.
#
# Everything is fetched at configure time via FetchContent (no find_package,
# no manual installs). The only exceptions are OpenGL (GLCore) and the audio
# runtime libraries (threads, libdl, libm), all found and linked in
# engine/src/platform/CMakeLists.txt; doctest is gated by CORUNDUM_BUILD_TESTS.
#
# Each dependency is a release or commit archive checked by URL_HASH, not a git
# clone: FetchContent's shallow clone still fetches every branch tip (196 MB for
# nlohmann/json alone), and the clones cost ~30 s of every fresh configure
# against ~9 s for the archives. To move a pin, change the URL and replace the
# hash with the output of `curl -sL <url> | shasum -a 256`.
#
# FETCHCONTENT_QUIET is forced to FALSE so dependency configure logs stay
# visible.

include_guard(GLOBAL)

set(FETCHCONTENT_QUIET FALSE)
include(FetchContent)

# json.tar.xz is the release asset upstream publishes for FetchContent: the CMake
# files and headers without the test suite.
FetchContent_Declare(
    nlohmann_json
    URL      https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
    URL_HASH SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa
)
FetchContent_MakeAvailable(nlohmann_json)

FetchContent_Declare(
    nlohmann_json_schema_validator
    URL      https://github.com/pboettch/json-schema-validator/archive/refs/tags/2.4.1.tar.gz
    URL_HASH SHA256=0c8bf7ba59bd50e312d82da4bab1d49cf3e2211cfbd659472f9c90505d2a4e4c
)
FetchContent_MakeAvailable(nlohmann_json_schema_validator)

if(CORUNDUM_BUILD_TESTS)
  # Test-only dependency: skip the fetch entirely when tests are not built.
  FetchContent_Declare(
        doctest
        URL      https://github.com/doctest/doctest/archive/refs/tags/v2.5.3.tar.gz
        URL_HASH SHA256=174ebc4e769928959614789c5b4e9c3d0a0f81a62bb608756b127bfebfb21331
    )
  FetchContent_MakeAvailable(doctest)

  # MSVC forward-declares std::basic_ostream, so doctest's generic stringifier
  # cannot stream a std::string_view there; force the real standard headers for
  # every test target (one place, so a new target can't miss it).
  target_compile_definitions(doctest INTERFACE DOCTEST_CONFIG_USE_STD_HEADERS)
endif()

FetchContent_Declare(
    imgui
    URL      https://github.com/ocornut/imgui/archive/refs/tags/v1.93.1.tar.gz
    URL_HASH SHA256=ab054563b427b32d3096a1bd975813d355aaabecfeb537f13cfda9d1dedfe2af
)
FetchContent_MakeAvailable(imgui)

FetchContent_Declare(
    glfw
    URL      https://github.com/glfw/glfw/archive/refs/tags/3.5.1.tar.gz
    URL_HASH SHA256=5234f4f29473e9a06bc7847d8371858dd135d38466eeeaa652fdc9f8f9ff0c20
)
set(GLFW_BUILD_DOCS     OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS    OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(glfw)

FetchContent_Declare(
    freetype
    URL      https://gitlab.freedesktop.org/freetype/freetype/-/archive/VER-2-15-0/freetype-VER-2-15-0.tar.gz
    URL_HASH SHA256=87c7f1f8699b91e89f773f7dcfa505b044e1dae67f62a55d4e29c3afdcac4fb8
)
FetchContent_MakeAvailable(freetype)

# GLFW and FreeType ship doc comments that clang's -Wdocumentation flags. Mark
# the targets SYSTEM so their include directories are warning-suppressed in
# consumers instead of fixing third-party headers we do not own.
set_target_properties(glfw freetype PROPERTIES SYSTEM TRUE)

# SDL_GameControllerDB: the community gamepad mapping database. GLFW's built-in table is a subset
# that lacks common pads (the 8BitDo Pro 2 on macOS), so the GLFW backend embeds this file's rows
# for the build platform and loads them at startup (engine/src/platform/CMakeLists.txt). Data
# only: the repository has no CMakeLists.txt, so MakeAvailable just populates the source tree.
FetchContent_Declare(
    sdl_gamecontrollerdb
    URL      https://github.com/mdqinc/SDL_GameControllerDB/archive/ad9777100860e892d4970b7061e0efddd08f9f8a.tar.gz # master on 27-Dec-2026
    URL_HASH SHA256=0357b7f1c80406c9f46ad581b54e4c44daf8664864c871ae94fc134c870f2a40
)
FetchContent_MakeAvailable(sdl_gamecontrollerdb)

FetchContent_Declare(
    sokol
    URL      https://github.com/floooh/sokol/archive/3cfdd911c21bec5cdbc7d404bb46df07415c0605.tar.gz # master on 29-Dec-2026
    URL_HASH SHA256=fc172a111f03e0fb570aace925f617a810768b3bfca1f30e0f23b38dfb0181b2
)
FetchContent_MakeAvailable(sokol)

FetchContent_Declare(
    stb
    URL      https://github.com/nothings/stb/archive/21866938dc8288aec83f31bb02e655a0d3847cd7.tar.gz # master on 11-Dec-2026
    URL_HASH SHA256=53acae7521c3456309e5ca44a738819040e2c458b1a8e808d2950abbea5e146c
)
FetchContent_MakeAvailable(stb)

FetchContent_Declare(
    miniaudio
    URL      https://github.com/mackron/miniaudio/archive/refs/tags/0.11.26.tar.gz
    URL_HASH SHA256=838ba55a21c9142adf7b76bdc4351e5cd8b7ae128f46b25ec25f94ae9969c600
    # Header-only use: a SOURCE_SUBDIR with no CMakeLists.txt makes MakeAvailable only populate the
    # source tree, never configure or build miniaudio's own examples and tests.
    SOURCE_SUBDIR  header-only
)
FetchContent_MakeAvailable(miniaudio)
