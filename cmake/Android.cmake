# CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)
# Application Android : la bibliothèque que charge Activite.java. Inclus par
# CMakeLists.txt, lui-même appelé par android/app/build.gradle avec le CMake du NDK.
# Même chemin de rendu que la version web : OpenGL ES 2.
set(glue ${ANDROID_NDK}/sources/android/native_app_glue)
target_sources(crocelec PRIVATE src/Android.cpp
    ${IMGUI_DIR}/backends/imgui_impl_android.cpp ${glue}/android_native_app_glue.c)
target_include_directories(crocelec SYSTEM PRIVATE ${glue})
target_compile_definitions(crocelec PRIVATE IMGUI_IMPL_OPENGL_ES2)
set_source_files_properties(src/main.cpp PROPERTIES COMPILE_DEFINITIONS main=crocelec_main)
set_source_files_properties(${glue}/android_native_app_glue.c PROPERTIES COMPILE_OPTIONS -Wno-unused-parameter)
target_link_libraries(crocelec PRIVATE android log EGL GLESv2)
# Sans cela, l'éditeur de liens jette le point d'entrée, qu'il croit inutile.
target_link_options(crocelec PRIVATE -u ANativeActivity_onCreate)

if(CROCELEC_MINIAUDIO)
    crocelec_ajouter_miniaudio(crocelec)
endif()
# Les trois architectures écrivent le même fichier, que Gradle met dans l'APK.
if(CROCELEC_LICENCES_ANDROID)
    crocelec_composer_licences(${CROCELEC_LICENCES_ANDROID})
endif()
