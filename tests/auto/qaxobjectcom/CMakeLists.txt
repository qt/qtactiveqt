# Copyright (C) 2024 The Qt Company Ltd.
# SPDX-License-Identifier: BSD-3-Clause

if(NOT QT_BUILD_STANDALONE_TESTS AND NOT QT_BUILDING_QT)
    cmake_minimum_required(VERSION 3.16)
    project(tst_qaxobjectcom LANGUAGES CXX)
    find_package(Qt6BuildInternals REQUIRED COMPONENTS STANDALONE_TEST)
endif()

# Configure the manifest file to point to the com_server dll
# because the dll name is different in debug and release
set(TestServerDll "TestServer${CMAKE_DEBUG_POSTFIX}.dll")
configure_file(
    tst_qaxobjectcom.exe.manifest.in
    tst_qaxobjectcom.exe.manifest
)

qt_internal_add_test(tst_qaxobjectcom
    SOURCES
        propertynotifysource.h
        strictconnectionpoint.h
        tst_qaxobjectcom.cpp
        ${CMAKE_CURRENT_BINARY_DIR}/tst_qaxobjectcom.exe.manifest
    LIBRARIES
        Qt::AxContainer
        Qt::CorePrivate
        Qt::AxBasePrivate
)

# Embed the manifest file into the binary for registry free COM
target_link_options(tst_qaxobjectcom PRIVATE "/MANIFEST")

# Build the com_server automatically
add_subdirectory(testserver)
add_dependencies(tst_qaxobjectcom testserver)

# Generate qaxobject COM wrapper for our COM test server
qt6_target_typelibs(tst_qaxobjectcom
    LIBRARIES
        ${CMAKE_CURRENT_BINARY_DIR}/testserver/testserverlib.tlb
)

# Type library the test loads for in-process event source type info
target_compile_definitions(tst_qaxobjectcom PRIVATE
    TESTSERVER_TLB="${CMAKE_CURRENT_BINARY_DIR}/testserver/testserverlib.tlb"
)
