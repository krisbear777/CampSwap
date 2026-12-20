cmake_minimum_required(VERSION 3.21)

project(CampSwap VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Quick QuickControls2 QuickDialogs2 Sql Gui Network HttpServer)

qt_standard_project_setup(REQUIRES 6.5)

qt_add_executable(appCampSwap
    WIN32
    main.cpp
    src/models.h
    src/utils.h
    src/utils.cpp
    src/database.h
    src/database.cpp
    src/authmanager.h
    src/authmanager.cpp
    src/productmanager.h
    src/productmanager.cpp
    src/ordermanager.h
    src/ordermanager.cpp
    src/adminmanager.h
    src/adminmanager.cpp
    src/appbackend.h
    src/appbackend.cpp
    src/marketserver.h
    src/marketserver.cpp
)

qt_add_qml_module(appCampSwap
    URI CampSwap
    VERSION 1.0
    QML_FILES
        Main.qml
        Toast.qml
        LoginPage.qml
        MainPage.qml
        HomePage.qml
        ProductCard.qml
        ProductDetailDialog.qml
        PublishPage.qml
        MyProductsPage.qml
        OrdersPage.qml
        ProfilePage.qml
        AdminPage.qml
)

target_include_directories(appCampSwap PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

target_link_libraries(appCampSwap
    PRIVATE
        Qt6::Quick
        Qt6::QuickControls2
        Qt6::QuickDialogs2
        Qt6::Sql
        Qt6::Gui
        Qt6::Network
        Qt6::HttpServer
)

set(CMAKE_INSTALL_PREFIX "/opt/${PROJECT_NAME}" CACHE PATH "Install path prefix" FORCE)
install(TARGETS appCampSwap
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
