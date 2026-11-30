cmake_minimum_required(VERSION 3.16)

project(IdyllwildApp VERSION 0.1 LANGUAGES CXX)

if(APPLE AND NOT IOS)
    enable_language(OBJCXX)
endif()

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets Network Multimedia)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets Network Multimedia)

set(PROJECT_SOURCES
        main.cpp
        mainidyll.cpp
        mainidyll.h
        mainidyll.ui
        session.cpp
        createinquiry.cpp
        repairexport.cpp
        invoice.cpp
        invoice.h
        invoiceupload.cpp
        invoicepayments.cpp
        IdyllwildSync.h
        pendinginquiries.cpp
        inquiryrecords.cpp
        inquiryarchive.cpp
        firestore.cpp
        firestore.h
        preferredcontact.cpp
        preferredcontact.h
        brandstyle.h
        sounds.qrc
        repairstatus.h
        branding.qrc
)

if(APPLE AND NOT IOS)
    find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Concurrent)
    list(APPEND PROJECT_SOURCES macosinvoice.mm)
endif()

if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)
    qt_add_executable(IdyllwildApp
        MANUAL_FINALIZATION
        ${PROJECT_SOURCES}
    )
# Define target properties for Android with Qt 6 as:
#    set_property(TARGET IdyllwildApp APPEND PROPERTY QT_ANDROID_PACKAGE_SOURCE_DIR
#                 ${CMAKE_CURRENT_SOURCE_DIR}/android)
# For more information, see https://doc.qt.io/qt-6/qt-add-executable.html#target-creation
else()
    if(ANDROID)
        add_library(IdyllwildApp SHARED
            ${PROJECT_SOURCES}
        )
# Define properties for Android with Qt 5 after find_package() calls as:
#    set(ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android")
    else()
        add_executable(IdyllwildApp
            ${PROJECT_SOURCES}
        )
    endif()
endif()

option(IDYLLWILD_STRIPE_SANDBOX "Use local Firebase and Stripe test services" OFF)
set(IDYLLWILD_STRIPE_API_ORIGIN "https://idyllwild-payments.idyllwild-electronics.workers.dev" CACHE STRING "HTTPS origin for the live invoice payment API")
if(IDYLLWILD_STRIPE_SANDBOX)
    target_compile_definitions(IdyllwildApp PRIVATE IDYLLWILD_STRIPE_SANDBOX)
elseif(IDYLLWILD_STRIPE_API_ORIGIN)
    if(NOT IDYLLWILD_STRIPE_API_ORIGIN MATCHES "^https://[A-Za-z0-9][A-Za-z0-9.-]*\\.[A-Za-z0-9]+$")
        message(FATAL_ERROR "Use an HTTPS hostname with no path or trailing slash for the payment API.")
    endif()
    target_compile_definitions(IdyllwildApp PRIVATE IDYLLWILD_STRIPE_API_ORIGIN="${IDYLLWILD_STRIPE_API_ORIGIN}")
endif()

target_link_libraries(IdyllwildApp PRIVATE Qt${QT_VERSION_MAJOR}::Widgets Qt${QT_VERSION_MAJOR}::Network
    Qt${QT_VERSION_MAJOR}::Multimedia)

if(APPLE AND NOT IOS)
    target_link_libraries(IdyllwildApp PRIVATE Qt${QT_VERSION_MAJOR}::Concurrent "-framework AppKit" "-framework Security")
    target_compile_options(IdyllwildApp PRIVATE $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>)
endif()

target_compile_definitions(IdyllwildApp PRIVATE
    $<$<CONFIG:Debug>:IDYLLWILD_ENABLE_LOCAL_TEST_ACCOUNT>
)

# Qt for iOS sets MACOSX_BUNDLE_GUI_IDENTIFIER automatically since Qt 6.1.
# If you are developing for iOS or macOS you should consider setting an
# explicit, fixed bundle identifier manually though.
if(${QT_VERSION} VERSION_LESS 6.1.0)
  set(BUNDLE_ID_OPTION MACOSX_BUNDLE_GUI_IDENTIFIER com.example.IdyllwildApp)
endif()
set_target_properties(IdyllwildApp PROPERTIES
    ${BUNDLE_ID_OPTION}
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

if(APPLE)
    set_target_properties(IdyllwildApp PROPERTIES
        MACOSX_BUNDLE_GUI_IDENTIFIER com.idyllwild.IdyllwildApp
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/macos/Info.plist.default.in")
    set_source_files_properties(branding/IdyllwildApp.icns PROPERTIES
        MACOSX_PACKAGE_LOCATION Resources)
    target_sources(IdyllwildApp PRIVATE branding/IdyllwildApp.icns)
    set_target_properties(IdyllwildApp PROPERTIES
        MACOSX_BUNDLE_ICON_FILE IdyllwildApp.icns)
endif()

if(WIN32)
    configure_file(packaging/windows_app.rc.in
        "${CMAKE_CURRENT_BINARY_DIR}/windows_app.rc" @ONLY)
    target_sources(IdyllwildApp PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/windows_app.rc")
endif()

set(IDYLLWILD_SPARKLE_DIR "" CACHE PATH "Directory containing Sparkle.framework")
set(IDYLLWILD_UPDATE_PUBLIC_KEY "" CACHE STRING "Sparkle EdDSA public key")
set(IDYLLWILD_UPDATE_REPOSITORY "" CACHE STRING "GitHub repository hosting updates")
set(IDYLLWILD_UPDATE_BUILD "" CACHE STRING "Monotonically increasing update build number")
set(IDYLLWILD_UPDATE_TAG "" CACHE STRING "GitHub release tag for this build")

if(IDYLLWILD_UPDATE_PUBLIC_KEY)
    if(NOT CMAKE_SYSTEM_NAME STREQUAL "Darwin" OR NOT QT_VERSION_MAJOR EQUAL 6
       OR NOT EXISTS "${IDYLLWILD_SPARKLE_DIR}/Sparkle.framework/Sparkle"
       OR NOT IDYLLWILD_UPDATE_PUBLIC_KEY MATCHES "^[A-Za-z0-9+/]+=$"
       OR NOT IDYLLWILD_UPDATE_REPOSITORY MATCHES "^[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+$"
       OR NOT IDYLLWILD_UPDATE_BUILD MATCHES "^[1-9][0-9]*$"
       OR NOT IDYLLWILD_UPDATE_TAG MATCHES "^macos-build-[0-9]+$")
        message(FATAL_ERROR "macOS updates require Qt 6, Sparkle, an EdDSA public key, and release metadata.")
    endif()

    enable_language(OBJCXX)
    set(IDYLLWILD_UPDATE_FEED
        "https://github.com/${IDYLLWILD_UPDATE_REPOSITORY}/releases/download/${IDYLLWILD_UPDATE_TAG}/appcast.xml")
    target_sources(IdyllwildApp PRIVATE macos/updates.mm)
    target_compile_options(IdyllwildApp PRIVATE
        "$<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>"
        "$<$<COMPILE_LANGUAGE:OBJCXX>:-F${IDYLLWILD_SPARKLE_DIR}>")
    target_compile_definitions(IdyllwildApp PRIVATE IDYLLWILD_MAC_UPDATES
        IDYLLWILD_UPDATE_REPOSITORY="${IDYLLWILD_UPDATE_REPOSITORY}"
        IDYLLWILD_UPDATE_BUILD=${IDYLLWILD_UPDATE_BUILD})
    target_link_libraries(IdyllwildApp PRIVATE "${IDYLLWILD_SPARKLE_DIR}/Sparkle.framework" "-framework Foundation")
    set_target_properties(IdyllwildApp PROPERTIES
        OBJCXX_STANDARD 17
        OBJCXX_STANDARD_REQUIRED TRUE
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/macos/Info.plist.in"
        MACOSX_BUNDLE_BUNDLE_VERSION "${IDYLLWILD_UPDATE_BUILD}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}.0"
        BUILD_RPATH "@executable_path/../Frameworks")
    add_custom_command(TARGET IdyllwildApp POST_BUILD
        COMMAND ditto "${IDYLLWILD_SPARKLE_DIR}/Sparkle.framework"
            "$<TARGET_BUNDLE_DIR:IdyllwildApp>/Contents/Frameworks/Sparkle.framework"
        VERBATIM)
endif()

include(GNUInstallDirs)
install(TARGETS IdyllwildApp
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

if(UNIX AND NOT APPLE)
    configure_file(packaging/idyllwildapp.desktop.in
        "${CMAKE_CURRENT_BINARY_DIR}/IdyllwildApp.desktop" COPYONLY)
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/IdyllwildApp.desktop"
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES branding/idyllwildapp-512.png
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/512x512/apps
        RENAME idyllwildapp.png)
endif()

if(QT_VERSION_MAJOR EQUAL 6)
    qt_finalize_executable(IdyllwildApp)
endif()
