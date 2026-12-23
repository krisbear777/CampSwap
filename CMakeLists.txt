cmake_minimum_required(VERSION 3.21)

project(CampSwap VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Quick QuickControls2 QuickDialogs2 Sql Gui Network HttpServer)

qt_standard_project_setup(REQUIRES 6.5 SUPPORTS_UP_TO 6.8)

qt_add_executable(appCampSwap
    WIN32
    main.cpp

    include/adminmanager.h
    include/appbackend.h
    include/authmanager.h
    include/database.h
    include/marketserver.h
    include/messagemanager.h
    include/models.h
    include/ordermanager.h
    include/passwordrecovery.h
    include/productmanager.h
    include/utils.h

    src/adminmanager.cpp
    src/appbackend.cpp
    src/authmanager.cpp
    src/database.cpp
    src/marketserver.cpp
    src/messagemanager.cpp
    src/ordermanager.cpp
    src/passwordrecovery.cpp
    src/productmanager.cpp
    src/utils.cpp
)

qt_add_qml_module(appCampSwap
    URI CampSwap
    VERSION 1.0
    QML_FILES
        qml/Main.qml

        qml/pages/AdminPage.qml
        qml/pages/HomePage.qml
        qml/pages/LoginPage.qml
        qml/pages/MainPage.qml
        qml/pages/MessagesPage.qml
        qml/pages/MyProductsPage.qml
        qml/pages/OrdersPage.qml
        qml/pages/ProfilePage.qml
        qml/pages/PublishPage.qml

        qml/components/PasswordRecoveryDialog.qml
        qml/components/PasswordResetReviews.qml
        qml/components/ProductCard.qml
        qml/components/ProductDetailDialog.qml
        qml/components/ServerSettingsDialog.qml
        qml/components/Toast.qml
)

target_include_directories(appCampSwap PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)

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
