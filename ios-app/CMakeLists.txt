cmake_minimum_required(VERSION 3.25)

project(mgshd_ios LANGUAGES CXX OBJCXX)
add_subdirectory(../ios-cpu ios-cpu)

set(REXGLUE_IOS_SOURCE "" CACHE PATH "Patched ReXGlue 0.13.1 source tree")
set(REXGLUE_IOS_LIB_DIR "${REXGLUE_IOS_SOURCE}/out/ios-arm64"
    CACHE PATH "Directory containing the Release iOS runtime libraries")
set(MGSHD_BUNDLE_IDENTIFIER "org.mgshdrecomp.ios"
    CACHE STRING "Bundle identifier for the local Metal Gear Solid HD Collection build")

set(MGSHD_APP_ICON_ASSETS "${CMAKE_CURRENT_SOURCE_DIR}/../local/AppIcon.xcassets"
    CACHE PATH "Optional local asset catalog containing AppIcon")
if (IS_DIRECTORY "${MGSHD_APP_ICON_ASSETS}/AppIcon.appiconset")
  set(mgshd_icon_info [=[
    <key>CFBundleIcons</key>
    <dict>
        <key>CFBundlePrimaryIcon</key>
        <dict>
            <key>CFBundleIconName</key>
            <string>AppIcon</string>
            <key>CFBundleIconFiles</key>
            <array><string>AppIcon60x60</string></array>
        </dict>
    </dict>
    <key>CFBundleIcons~ipad</key>
    <dict>
        <key>CFBundlePrimaryIcon</key>
        <dict>
            <key>CFBundleIconName</key>
            <string>AppIcon</string>
            <key>CFBundleIconFiles</key>
            <array><string>AppIcon60x60</string><string>AppIcon76x76</string></array>
        </dict>
    </dict>
]=])
endif()

if (NOT EXISTS "${REXGLUE_IOS_SOURCE}/thirdparty/sdl3/include/SDL3/SDL_main.h")
  message(FATAL_ERROR "Set REXGLUE_IOS_SOURCE to the patched ReXGlue checkout with submodules")
endif ()

add_executable(mgshd MACOSX_BUNDLE main.mm game_overlay.mm game_settings.mm guest_hooks.mm
  shader_store_sharing.mm ../game_fixes.cpp ../title_switch.cpp)
set_target_properties(mgshd PROPERTIES
  CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF
  MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Info.plist.in"
  MACOSX_BUNDLE_GUI_IDENTIFIER "${MGSHD_BUNDLE_IDENTIFIER}"
  OBJCXX_STANDARD 23 OBJCXX_STANDARD_REQUIRED ON OBJCXX_EXTENSIONS OFF
  XCODE_ATTRIBUTE_CODE_SIGN_ENTITLEMENTS "${CMAKE_CURRENT_SOURCE_DIR}/App.entitlements"
  BUILD_WITH_INSTALL_RPATH ON INSTALL_RPATH "@executable_path/Frameworks")
target_include_directories(mgshd PRIVATE
  "${REXGLUE_IOS_SOURCE}/include" "${REXGLUE_SDK}/include" "${MGSHD_GENERATED_DIR}"
  "${CMAKE_CURRENT_SOURCE_DIR}/.."
  "${REXGLUE_IOS_SOURCE}/thirdparty/sdl3/include")
target_compile_definitions(mgshd PRIVATE REX_PHYSICAL_OFFSET_IN_CODE=1)
target_compile_options(mgshd PRIVATE -fexperimental-library -fno-char8_t -fobjc-arc)
target_link_libraries(mgshd PRIVATE mgshd_ios_cpu
  "-framework Foundation" "-framework UIKit" "-framework CoreGraphics"
  "-framework UniformTypeIdentifiers")

set(linked_libraries rexbase rexppc rexapp rexkernel rexxam rexxbdm SDL3.0 rexgpu-xenos-vulkan)
set(runtime_modules rexfilesystem rexhid rexapu rexui rexgpu rexapu-sdl3
    rexhid-sdl3 rexui-sdl3)
set(bundled_libraries)
foreach (name IN LISTS linked_libraries runtime_modules)
  set(library "${REXGLUE_IOS_LIB_DIR}/lib${name}.dylib")
  if (NOT EXISTS "${library}")
    message(FATAL_ERROR "Missing iOS runtime library ${library}")
  endif ()
  list(APPEND bundled_libraries "${library}")
  if (name IN_LIST linked_libraries)
    target_link_libraries(mgshd PRIVATE "${library}")
  endif ()
endforeach ()

add_library(mgshd_remoteio SHARED remoteio.mm)
set_target_properties(mgshd_remoteio PROPERTIES
  OUTPUT_NAME rexapu-remoteio
  BUILD_WITH_INSTALL_RPATH ON INSTALL_RPATH "@loader_path"
  OBJCXX_STANDARD 23 OBJCXX_STANDARD_REQUIRED ON OBJCXX_EXTENSIONS OFF)
target_include_directories(mgshd_remoteio PRIVATE "${REXGLUE_SDK}/include")
target_compile_options(mgshd_remoteio PRIVATE -fexperimental-library -fno-char8_t -fobjc-arc)
target_link_libraries(mgshd_remoteio PRIVATE
  "${REXGLUE_IOS_LIB_DIR}/librexbase.dylib" objc
  "-framework Foundation" "-framework AVFoundation" "-framework AudioToolbox")
add_dependencies(mgshd mgshd_remoteio)

# The three games, each a library of its own next to the runtime (title_switch.h): all programs of
# the collection load at the same address, so only <game>_image is exported.
include("${REXGLUE_SDK}/lib/cmake/rexglue/rexglue_recomp_options.cmake")
rexglue_recomp_options(game_options game_optimized)
cmake_path(GET MGSHD_GENERATED_DIR PARENT_PATH generated_root)
foreach (game IN ITEMS mgs2 mgs3 mgspw)
  if (NOT EXISTS "${generated_root}/${game}/sources.cmake")
    message(FATAL_ERROR "Run rexglue codegen ${game}_manifest.toml before configuring this target")
  endif ()
  include("${generated_root}/${game}/sources.cmake")
  add_library(${game} SHARED ${GENERATED_SOURCES} ../game_fixes_${game}.cpp ../title_switch.cpp)
  set_target_properties(${game} PROPERTIES
    CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF CXX_VISIBILITY_PRESET hidden
    BUILD_WITH_INSTALL_RPATH ON INSTALL_RPATH "@loader_path")
  target_include_directories(${game} PRIVATE
    "${REXGLUE_IOS_SOURCE}/include" "${REXGLUE_SDK}/include" "${generated_root}/${game}"
    "${CMAKE_CURRENT_SOURCE_DIR}/..")
  target_compile_definitions(${game} PRIVATE REX_PHYSICAL_OFFSET_IN_CODE=1)
  target_compile_options(${game} PRIVATE
    ${game_options} -fexperimental-library -fno-char8_t -fno-strict-aliasing)
  target_precompile_headers(${game} PRIVATE "${generated_root}/${game}/${game}_pch.h")
  target_link_options(${game} PRIVATE "LINKER:-exported_symbol,_${game}_image")
  foreach (name IN ITEMS rexxam rexxbdm rexkernel rexppc rexbase)
    target_link_libraries(${game} PRIVATE "${REXGLUE_IOS_LIB_DIR}/lib${name}.dylib")
  endforeach ()
  target_link_libraries(mgshd PRIVATE ${game})
  list(APPEND bundled_libraries "$<TARGET_FILE:${game}>")
endforeach ()

# The two MSX games inside Metal Gear Solid 3: DLLs the runtime loads by name.
foreach (module IN ITEMS mg1 mg2)
  include("${generated_root}/${module}/sources.cmake")
  add_library(mgs3_${module} SHARED ${GENERATED_SOURCES})
  set_target_properties(mgs3_${module} PROPERTIES
    CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF CXX_VISIBILITY_PRESET hidden
    BUILD_WITH_INSTALL_RPATH ON INSTALL_RPATH "@loader_path")
  target_include_directories(mgs3_${module} PRIVATE
    "${REXGLUE_SDK}/include" "${generated_root}/${module}")
  target_compile_definitions(mgs3_${module} PRIVATE REX_PHYSICAL_OFFSET_IN_CODE=1)
  target_compile_options(mgs3_${module} PRIVATE ${game_options} -fno-char8_t -fno-strict-aliasing)
  target_precompile_headers(mgs3_${module} PRIVATE "${generated_root}/${module}/${module}_pch.h")
  foreach (name IN ITEMS rexxam rexkernel rexppc rexbase)
    target_link_libraries(mgs3_${module} PRIVATE "${REXGLUE_IOS_LIB_DIR}/lib${name}.dylib")
  endforeach ()
  add_dependencies(mgshd mgs3_${module})
  list(APPEND bundled_libraries "$<TARGET_FILE:mgs3_${module}>")
endforeach ()

set(MGSHD_METAL_DRIVER "" CACHE FILEPATH "librexgpu-xenos-metal.dylib built by metal-driver/build-ios.sh")
if (MGSHD_METAL_DRIVER)
  if (NOT EXISTS "${MGSHD_METAL_DRIVER}")
    message(FATAL_ERROR "Missing Metal driver ${MGSHD_METAL_DRIVER}")
  endif ()
  list(APPEND bundled_libraries "${MGSHD_METAL_DRIVER}")
endif ()
list(APPEND bundled_libraries "$<TARGET_FILE:mgshd_remoteio>")

set_property(TARGET mgshd APPEND PROPERTY LINK_DEPENDS "${bundled_libraries}")
add_custom_command(TARGET mgshd POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_BUNDLE_DIR:mgshd>/Frameworks"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different ${bundled_libraries}
          "$<TARGET_BUNDLE_DIR:mgshd>/Frameworks"
  VERBATIM)

# The shader store recorded while playing (local/shader-store, made with
# tools/merge_shader_store.py), shipped in the app and installed at launch by shader_store_seed.h.
# It holds game microcode, so it stays in the private local folder.
set(MGSHD_SHADER_STORE "${CMAKE_CURRENT_SOURCE_DIR}/../local/shader-store"
    CACHE PATH "Optional folder of recorded shader store files to ship in the app")
file(GLOB store_files CONFIGURE_DEPENDS "${MGSHD_SHADER_STORE}/*.xsh" "${MGSHD_SHADER_STORE}/*.xpso")
if (store_files)
  set_property(TARGET mgshd APPEND PROPERTY LINK_DEPENDS "${store_files}")
  add_custom_command(TARGET mgshd POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_BUNDLE_DIR:mgshd>/shader-store"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${store_files}
            "$<TARGET_BUNDLE_DIR:mgshd>/shader-store"
    VERBATIM)
endif ()

if (mgshd_icon_info)
  file(GLOB_RECURSE icon_files CONFIGURE_DEPENDS "${MGSHD_APP_ICON_ASSETS}/*")
  set_property(TARGET mgshd APPEND PROPERTY LINK_DEPENDS "${icon_files}")
  add_custom_command(TARGET mgshd POST_BUILD
    COMMAND xcrun actool --compile "$<TARGET_BUNDLE_DIR:mgshd>"
            --platform iphoneos --minimum-deployment-target "${CMAKE_OSX_DEPLOYMENT_TARGET}"
            --target-device iphone --target-device ipad --app-icon AppIcon
            --output-partial-info-plist "${CMAKE_CURRENT_BINARY_DIR}/AppIcon-info.plist"
            "${MGSHD_APP_ICON_ASSETS}"
    VERBATIM)
endif()
