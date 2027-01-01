# CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)

cmake_minimum_required(VERSION 3.16)

# Paquet pour Mac : le programme doit démarrer sur un système plus ancien que
# celui qui le construit. À fixer avant project(). Le GLFW de Homebrew, lui,
# n'accepte que le système courant : la construction ordinaire n'est pas touchée.
if(CROCELEC_GLFW_EMBARQUE AND NOT CMAKE_OSX_DEPLOYMENT_TARGET AND NOT DEFINED ENV{MACOSX_DEPLOYMENT_TARGET})
    set(CMAKE_OSX_DEPLOYMENT_TARGET 10.15 CACHE STRING "Plus ancien macOS accepté")
endif()

project(crocelec VERSION 0.1.0 LANGUAGES CXX)
if(ANDROID)
    enable_language(C)      # android_native_app_glue, fourni par le NDK
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# ─── Options de construction (bureau) ─────────────────────────────────────
include(GNUInstallDirs)
include(cmake/Dependances.cmake)

# Windows n'a pas de GLFW installé : embarqué d'office. Ailleurs, celui du
# système par défaut ; les paquets distribués demandent l'autre.
option(CROCELEC_GLFW_EMBARQUE "Télécharger GLFW (version épinglée) et le lier en statique" ${WIN32})
option(CROCELEC_GLES "OpenGL ES 2 par EGL au lieu d'OpenGL (Raspberry Pi)" OFF)
if(APPLE)
    set(CROCELEC_MINIAUDIO_DEFAUT OFF)      # AudioToolbox suffit
else()
    set(CROCELEC_MINIAUDIO_DEFAUT ON)
endif()
option(CROCELEC_MINIAUDIO "Son par miniaudio (téléchargé, version épinglée)" ${CROCELEC_MINIAUDIO_DEFAUT})

# Un seul .exe, sans vcruntime140.dll ni msvcp140.dll à fournir.
if(MSVC AND NOT DEFINED CMAKE_MSVC_RUNTIME_LIBRARY)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# ─── Dear ImGui (branche docking, commit épinglé dans imgui_pin.env) ──────
set(IMGUI_DIR ${CMAKE_CURRENT_SOURCE_DIR}/imgui)
if(NOT EXISTS "${IMGUI_DIR}/imgui.cpp")
    message(FATAL_ERROR "Dear ImGui absent de ${IMGUI_DIR}. Lance ./setup_imgui.sh d'abord.")
endif()

set(IMGUI_SOURCES
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
)

set(CROCELEC_SOURCES
    src/main.cpp
    src/App.cpp
    src/Circuit.cpp
    src/Boitier.cpp
    src/Mecanique.cpp
    src/Signal.cpp
    src/Oscillo.cpp
    src/Ckt.cpp
    src/Son.cpp
    src/Solver.cpp
    src/Schematic.cpp
    src/Panels.cpp
    src/Barre.cpp
    src/Instruments.cpp
    src/Courbe.cpp
    src/Labo.cpp
    src/FaceOscillo.cpp
    src/Export.cpp
    src/Multimetre.cpp
    src/Exemples.cpp
    src/ExemplesMpi.cpp
    src/Format.cpp
    src/Couleurs.cpp
    src/Png.cpp
    src/Serialize.cpp
)

if(ANDROID)
    add_library(crocelec SHARED ${CROCELEC_SOURCES} ${IMGUI_SOURCES})
else()
    add_executable(crocelec ${CROCELEC_SOURCES} ${IMGUI_SOURCES}
        src/FenetreGlfw.cpp ${IMGUI_DIR}/backends/imgui_impl_glfw.cpp)
endif()
target_include_directories(crocelec PRIVATE ${IMGUI_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_definitions(crocelec PRIVATE CROCELEC_VERSION="${PROJECT_VERSION}")

if(EMSCRIPTEN)
# ─── Version web (./build_wasm.sh, § 8.1 du cahier des charges) ───────────
target_sources(crocelec PRIVATE src/Web.cpp)
target_compile_definitions(crocelec PRIVATE IMGUI_IMPL_OPENGL_ES2 IMGUI_DISABLE_FILE_FUNCTIONS)
target_link_options(crocelec PRIVATE
    -sUSE_GLFW=3
    -sMIN_WEBGL_VERSION=1 -sMAX_WEBGL_VERSION=1
    -sINITIAL_MEMORY=64MB -sMAXIMUM_MEMORY=128MB -sALLOW_MEMORY_GROWTH=1
    -sASSERTIONS=0 -sFILESYSTEM=0 -sENVIRONMENT=web
    # Emscripten 6 ne descend pas sous Chrome 85, or Android 4.4 s'arrête à 81 :
    # Closure réécrit le JavaScript trop récent (??=, ||=), et l'échange
    # d'entiers 64 bits (BigInt) avec JavaScript, absent de Chrome 81, est coupé.
    -sMIN_CHROME_VERSION=85 -sWASM_BIGINT=0
    --closure=1 --closure-args=--language_out=ECMASCRIPT_2018
    -sEXPORTED_FUNCTIONS=_main,_malloc,_free
    -sEXPORTED_RUNTIME_METHODS=stringToNewUTF8
)
elseif(ANDROID)
# ─── Application Android (packaging/android/construire.sh) ────────────────
include(cmake/Android.cmake)
else()
# ─── GLFW + OpenGL ────────────────────────────────────────────────────────
target_sources(crocelec PRIVATE src/Dossiers.cpp)

if(CROCELEC_GLES)
    # Le chemin de rendu de la version web. GLFW charge EGL lui-même.
    find_library(CROCELEC_GLESV2_LIB NAMES GLESv2)
    find_library(CROCELEC_EGL_LIB NAMES EGL)
    if(NOT CROCELEC_GLESV2_LIB OR NOT CROCELEC_EGL_LIB)
        message(FATAL_ERROR "OpenGL ES absent (Debian : libgles2-mesa-dev libegl1-mesa-dev).")
    endif()
    target_link_libraries(crocelec PRIVATE ${CROCELEC_GLESV2_LIB} ${CROCELEC_EGL_LIB})
    target_compile_definitions(crocelec PRIVATE CROCELEC_GLES IMGUI_IMPL_OPENGL_ES2)
else()
    find_package(OpenGL REQUIRED)
    target_link_libraries(crocelec PRIVATE OpenGL::GL)
endif()

if(CROCELEC_GLFW_EMBARQUE)
    crocelec_embarquer_glfw()
    target_link_libraries(crocelec PRIVATE glfw)
else()
    find_package(glfw3 QUIET)
    if(glfw3_FOUND)
        target_link_libraries(crocelec PRIVATE glfw)
    else()
        find_package(PkgConfig REQUIRED)
        pkg_check_modules(GLFW REQUIRED glfw3)
        target_include_directories(crocelec PRIVATE ${GLFW_INCLUDE_DIRS})
        target_link_libraries(crocelec PRIVATE ${GLFW_LIBRARIES})
        target_link_directories(crocelec PRIVATE ${GLFW_LIBRARY_DIRS})
    endif()
endif()

if(CROCELEC_MINIAUDIO)
    crocelec_ajouter_miniaudio(crocelec)
endif()
target_link_libraries(crocelec PRIVATE ${CMAKE_DL_LIBS})     # chargeur OpenGL d'ImGui, glibc < 2.34

# ─── Windows : programme fenêtré, icône, version, chemins en UTF-8 ────────
if(WIN32)
    set_target_properties(crocelec PROPERTIES WIN32_EXECUTABLE ON)
    target_compile_definitions(crocelec PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
    target_link_libraries(crocelec PRIVATE shell32 ole32 uuid)
    if(MSVC)
        target_link_options(crocelec PRIVATE /ENTRY:mainCRTStartup /MANIFEST:NO)   # main() standard ; manifeste dans le .rc
    endif()
    enable_language(RC)
    configure_file(packaging/windows/crocelec.rc.in ${CMAKE_CURRENT_BINARY_DIR}/crocelec.rc @ONLY)
    target_sources(crocelec PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/crocelec.rc)
endif()

if(APPLE)
    target_sources(crocelec PRIVATE src/OuvertureMac.mm)     # fichiers ouverts depuis le Finder
    target_link_libraries(crocelec PRIVATE "-framework Cocoa" "-framework IOKit" "-framework CoreVideo" "-framework AudioToolbox")
endif()

# ─── Installation (base des paquets) ──────────────────────────────────────
crocelec_composer_licences(${CMAKE_CURRENT_BINARY_DIR}/licences.txt)
if(WIN32)
    install(TARGETS crocelec RUNTIME DESTINATION .)
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/licences.txt README.md DESTINATION .)
else()
    install(TARGETS crocelec RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/licences.txt README.md DESTINATION ${CMAKE_INSTALL_DOCDIR})
endif()
if(UNIX AND NOT APPLE)
    install(FILES packaging/linux/crocelec.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES packaging/linux/crocelec-mime.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/mime/packages RENAME crocelec.xml)
    install(FILES packaging/icones/crocelec.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
    foreach(n 16 32 48 64 128 256 512)
        install(FILES packaging/icones/crocelec-${n}.png
                DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/${n}x${n}/apps RENAME crocelec.png)
    endforeach()

    # .deb et .tar.gz : cpack, appelé par packaging/linux/construire.sh.
    set(CPACK_PACKAGE_NAME crocelec)
    set(CPACK_PACKAGE_CONTACT "Arnaud Verhille")
    set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/habib256/crocelec")
    set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Simulateur de circuits électriques pour le lycée")
    set(CPACK_STRIP_FILES ON)
    set(CPACK_DEBIAN_PACKAGE_SECTION education)
    set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
    # Cherchées au lancement par GLFW et miniaudio, donc invisibles pour shlibdeps.
    set(CPACK_DEBIAN_PACKAGE_DEPENDS "libx11-6, libxrandr2, libxinerama1, libxcursor1, libxi6, libxext6")
    if(CROCELEC_GLES)
        string(APPEND CPACK_DEBIAN_PACKAGE_DEPENDS ", libegl1")
    endif()
    set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "libpulse0 | libasound2t64 | libasound2, libgl1-mesa-dri, shared-mime-info, desktop-file-utils")
    include(CPack)
endif()

endif() # EMSCRIPTEN

if(MSVC)
    target_compile_options(crocelec PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/W3;/utf-8>")   # pas pour rc.exe
else()
    target_compile_options(crocelec PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()

# ─── Tests de recette du solveur (§ 11 du cahier des charges) ─────────────
# Sans interface : Circuit + Solver + Exemples ne dépendent pas d'ImGui, ce
# qui rend la suite instantanée et utilisable en CI.
enable_testing()
add_executable(crocelec_tests
    tests/test_solveur.cpp
    src/Circuit.cpp
    src/Boitier.cpp
    src/Mecanique.cpp
    src/Signal.cpp
    src/Oscillo.cpp
    src/Ckt.cpp
    src/Solver.cpp
    src/Exemples.cpp
    src/ExemplesMpi.cpp
    src/Format.cpp
    src/Couleurs.cpp
    src/Png.cpp
    src/Serialize.cpp
)
target_include_directories(crocelec_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
if(MSVC)
    target_compile_options(crocelec_tests PRIVATE /W3 /utf-8)
    target_compile_definitions(crocelec_tests PRIVATE NOMINMAX _CRT_SECURE_NO_WARNINGS)
endif()
add_test(NAME solveur COMMAND crocelec_tests)
