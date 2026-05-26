cmake_minimum_required(VERSION 3.18.0 FATAL_ERROR)
# CMP0000: Call the cmake_minimum_required() command at the beginning of the top-level
# CMakeLists.txt file even before calling the project() command.
# The cmake_minimum_required(VERSION) command implicitly invokes the cmake_policy(VERSION)
# command to specify that the current project code is written for the given range of CMake
# versions.
project(lxqt-organizer)

option(UPDATE_TRANSLATIONS "Update source translation translations/*.ts files" OFF)

# Version
set(LXQT_ORGANIZER_VERSION 0.7.4)

# Minimum Versions
set(LXQTBT_MINIMUM_VERSION "2.3.0")
set(LXQT_MINIMUM_VERSION "2.3.0")
set(LIBFMQT_MINIMUM_VERSION "2.3.0")
set(QT_MINIMUM_VERSION "6.6.0")

find_package(lxqt2-build-tools ${LXQTBT_MINIMUM_VERSION} REQUIRED)
find_package(lxqt ${LXQT_MINIMUM_VERSION} REQUIRED)
find_package(fm-qt6 ${LIBFMQT_MINIMUM_VERSION} REQUIRED)
find_package(Qt6 ${QT_MINIMUM_VERSION} REQUIRED COMPONENTS Widgets Concurrent DBus Svg LinguistTools)
find_package(KF6CalendarCore REQUIRED)
find_package(KF6Contacts REQUIRED)
find_package(Python3 REQUIRED COMPONENTS Interpreter)

include(GNUInstallDirs)
include(LXQtPreventInSourceBuilds)
include(LXQtCompilerSettings NO_POLICY_SCOPE)
include(LXQtTranslateTs)
include(LXQtTranslateDesktop)
include(Qt6TranslationLoader)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_INCLUDE_CURRENT_DIR OFF)

message(STATUS "Building ${PROJECT_NAME} ${LXQT_ORGANIZER_VERSION} with Qt ${Qt6_VERSION}")

add_custom_target(check-layer-includes
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/check-layer-includes.py
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    COMMENT "Checking source include layer boundaries"
    VERBATIM
)

add_custom_target(check-service-warnings
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/check-service-warnings.py
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    COMMENT "Checking service warning categories"
    VERBATIM
)

add_custom_target(check-precommit
    DEPENDS check-layer-includes check-service-warnings
)

set(LXQT_ORGANIZER_APP_HEADERS
    src/app/application.h
)

set(LXQT_ORGANIZER_APP_SOURCES
    src/app/main.cpp
    src/app/application.cpp
)

set(LXQT_ORGANIZER_CONTEXT_HEADERS
    src/app/applicationcontext.h
)

set(LXQT_ORGANIZER_CONTEXT_SOURCES
    src/app/applicationcontext.cpp
)

set(LXQT_ORGANIZER_COORDINATORS_HEADERS
    src/coordinators/reloadcoordinator.h
    src/coordinators/fontsizecontroller.h
    src/coordinators/preferencescontroller.h
)

set(LXQT_ORGANIZER_COORDINATORS_SOURCES
    src/coordinators/reloadcoordinator.cpp
    src/coordinators/fontsizecontroller.cpp
    src/coordinators/preferencescontroller.cpp
)

set(LXQT_ORGANIZER_UI_COLLECTIONS_HEADERS
    src/ui/collections/collectionpicker.h
    src/ui/collections/collectionvisibilityfilter.h
)

set(LXQT_ORGANIZER_UI_COLLECTIONS_SOURCES
    src/ui/collections/collectionpicker.cpp
    src/ui/collections/collectionvisibilityfilter.cpp
)

set(LXQT_ORGANIZER_UI_COLLECTION_UTILS_HEADERS
    src/ui/collections/collectionuiutils.h
)

set(LXQT_ORGANIZER_UI_COLLECTION_UTILS_SOURCES
    src/ui/collections/collectionuiutils.cpp
)

set(LXQT_ORGANIZER_UI_COLLECTIONS_FORMS
)

set(LXQT_ORGANIZER_UI_WIDGETS_HEADERS
    src/ui/widgets/daytimelinewidget.h
    src/ui/widgets/editorcombos.h
    src/ui/widgets/monthcalendarwidget.h
)

set(LXQT_ORGANIZER_UI_WIDGETS_SOURCES
    src/ui/widgets/daytimelinewidget.cpp
    src/ui/widgets/editorcombos.cpp
    src/ui/widgets/monthcalendarwidget.cpp
)

set(LXQT_ORGANIZER_UI_CORE_HEADERS
    src/ui/core/windowcontext.h
)

set(LXQT_ORGANIZER_UI_MESSAGES_HEADERS
    src/ui/messages/storageerrormessages.h
)

set(LXQT_ORGANIZER_UI_MESSAGES_SOURCES
    src/ui/messages/storageerrormessages.cpp
)

set(LXQT_ORGANIZER_UI_MODELS_HEADERS
    src/ui/models/contactmodel.h
    src/ui/models/contactsproxymodel.h
    src/ui/models/tasklistmodel.h
)

set(LXQT_ORGANIZER_UI_MODELS_SOURCES
    src/ui/models/contactmodel.cpp
    src/ui/models/contactsproxymodel.cpp
    src/ui/models/tasklistmodel.cpp
)

set(LXQT_ORGANIZER_UI_DIALOGS_HEADERS
    src/ui/dialogs/eventdialog.h
    src/ui/dialogs/contactdialog.h
    src/ui/dialogs/preferencesdialog.h
    src/ui/dialogs/taskdialog.h
)

set(LXQT_ORGANIZER_UI_DIALOGS_SOURCES
    src/ui/dialogs/eventdialog.cpp
    src/ui/dialogs/contactdialog.cpp
    src/ui/dialogs/preferencesdialog.cpp
    src/ui/dialogs/taskdialog.cpp
)

set(LXQT_ORGANIZER_UI_DIALOGS_FORMS
    src/ui/dialogs/eventdialog.ui
    src/ui/dialogs/contactdialog.ui
    src/ui/dialogs/preferencesdialog.ui
    src/ui/dialogs/taskdialog.ui
)

set(LXQT_ORGANIZER_PANES_HEADERS
    src/panes/calendarpane.h
    src/panes/calendarpanecontroller.h
    src/panes/contactspane.h
    src/panes/contactspanecontroller.h
    src/panes/iactivepane.h
)

set(LXQT_ORGANIZER_PANES_SOURCES
    src/panes/calendarpane.cpp
    src/panes/calendarpanecontroller.cpp
    src/panes/calendarpane_daytimeline.cpp
    src/panes/calendarpane_findbar.cpp
    src/panes/calendarpane_monthchrome.cpp
    src/panes/calendarpane_tasklist.cpp
    src/panes/contactspane.cpp
    src/panes/contactspanecontroller.cpp
)

set(LXQT_ORGANIZER_PANES_FORMS
    src/panes/calendarpane.ui
    src/panes/contactspane.ui
)

set(LXQT_ORGANIZER_SHELL_HEADERS
    src/shell/mainwindow.h
    src/shell/actionrouter.h
    src/shell/statusbarpresenter.h
    src/shell/windowsettingsstore.h
)

set(LXQT_ORGANIZER_SHELL_SOURCES
    src/shell/mainwindow.cpp
    src/shell/mainwindow_composition.cpp
    src/shell/actionrouter.cpp
    src/shell/statusbarpresenter.cpp
    src/shell/windowsettingsstore.cpp
)

set(LXQT_ORGANIZER_SHELL_FORMS
    src/shell/mainwindow.ui
    src/ui/dialogs/aboutdialog.ui
)

include(src/domain/sources.cmake)
include(src/services/sources.cmake)
include(src/storage/sources.cmake)

set(LXQT_ORGANIZER_TRANSLATABLE_SOURCES
    ${LXQT_ORGANIZER_APP_SOURCES}
    ${LXQT_ORGANIZER_APP_HEADERS}
    ${LXQT_ORGANIZER_CONTEXT_SOURCES}
    ${LXQT_ORGANIZER_CONTEXT_HEADERS}
    ${LXQT_ORGANIZER_COORDINATORS_SOURCES}
    ${LXQT_ORGANIZER_COORDINATORS_HEADERS}
    ${LXQT_ORGANIZER_UI_COLLECTIONS_SOURCES}
    ${LXQT_ORGANIZER_UI_COLLECTIONS_HEADERS}
    ${LXQT_ORGANIZER_UI_COLLECTION_UTILS_SOURCES}
    ${LXQT_ORGANIZER_UI_COLLECTION_UTILS_HEADERS}
    ${LXQT_ORGANIZER_UI_WIDGETS_SOURCES}
    ${LXQT_ORGANIZER_UI_WIDGETS_HEADERS}
    ${LXQT_ORGANIZER_UI_CORE_HEADERS}
    ${LXQT_ORGANIZER_UI_MESSAGES_SOURCES}
    ${LXQT_ORGANIZER_UI_MESSAGES_HEADERS}
    ${LXQT_ORGANIZER_UI_MODELS_SOURCES}
    ${LXQT_ORGANIZER_UI_MODELS_HEADERS}
    ${LXQT_ORGANIZER_UI_DIALOGS_SOURCES}
    ${LXQT_ORGANIZER_UI_DIALOGS_HEADERS}
    ${LXQT_ORGANIZER_PANES_SOURCES}
    ${LXQT_ORGANIZER_PANES_HEADERS}
    ${LXQT_ORGANIZER_SHELL_SOURCES}
    ${LXQT_ORGANIZER_SHELL_HEADERS}
    ${LXQT_ORGANIZER_DOMAIN_SOURCES}
    ${LXQT_ORGANIZER_DOMAIN_HEADERS}
    ${LXQT_ORGANIZER_STORAGE_API_SOURCES}
    ${LXQT_ORGANIZER_STORAGE_API_HEADERS}
    ${LXQT_ORGANIZER_STORAGE_SOURCES}
    ${LXQT_ORGANIZER_STORAGE_HEADERS}
    ${LXQT_ORGANIZER_SERVICES_SOURCES}
    ${LXQT_ORGANIZER_SERVICES_HEADERS}
)

set(LXQT_ORGANIZER_FORMS
    ${LXQT_ORGANIZER_UI_COLLECTIONS_FORMS}
    ${LXQT_ORGANIZER_UI_DIALOGS_FORMS}
    ${LXQT_ORGANIZER_PANES_FORMS}
    ${LXQT_ORGANIZER_SHELL_FORMS}
)

qt6_add_dbus_adaptor(LXQT_ORGANIZER_DBUS_SOURCES
    src/app/org.lxqt.LXQtOrganizer.Application.xml
    ${CMAKE_CURRENT_SOURCE_DIR}/src/app/application.h
    LXQtOrganizerApplication
    lxqtorganizerapplicationadaptor
    LXQtOrganizerApplicationAdaptor
)
set_property(SOURCE ${LXQT_ORGANIZER_DBUS_SOURCES} PROPERTY SKIP_AUTOGEN ON)

# Translations **********************************
lxqt_translate_ts(LXQT_ORGANIZER_QM_FILES
    UPDATE_TRANSLATIONS ${UPDATE_TRANSLATIONS}
    SOURCES
        ${LXQT_ORGANIZER_TRANSLATABLE_SOURCES}
        ${LXQT_ORGANIZER_FORMS}
    TRANSLATION_DIR
        src/translations
    INSTALL_DIR
        "${CMAKE_INSTALL_DATADIR}/${PROJECT_NAME}/translations"
)

qt6_translation_loader(LXQT_ORGANIZER_QM_LOADER
    "${CMAKE_INSTALL_FULL_DATADIR}/${PROJECT_NAME}/translations"
    ${PROJECT_NAME}
)

lxqt_translate_desktop(DESKTOP_FILES
    SOURCES
        "${CMAKE_CURRENT_SOURCE_DIR}/lxqt-organizer.desktop.in"
    TRANSLATION_DIR
        src/translations
    USE_YAML
)
#************************************************

add_library(lxqt_organizer_domain STATIC
    ${LXQT_ORGANIZER_DOMAIN_SOURCES}
    ${LXQT_ORGANIZER_DOMAIN_HEADERS}
)

target_include_directories(lxqt_organizer_domain
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src/domain
)

target_link_libraries(lxqt_organizer_domain
    PUBLIC
        Qt6::Core
        KF6::CalendarCore
        KF6::Contacts
)

add_library(lxqt_organizer_storage_api STATIC
    ${LXQT_ORGANIZER_STORAGE_API_SOURCES}
    ${LXQT_ORGANIZER_STORAGE_API_HEADERS}
)

target_include_directories(lxqt_organizer_storage_api
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src/storage/api
)

target_link_libraries(lxqt_organizer_storage_api
    PUBLIC
        lxqt_organizer_domain
)

add_library(lxqt_organizer_storage STATIC
    ${LXQT_ORGANIZER_STORAGE_SOURCES}
    ${LXQT_ORGANIZER_STORAGE_HEADERS}
)

target_include_directories(lxqt_organizer_storage
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src/storage
)

target_link_libraries(lxqt_organizer_storage
    PUBLIC
        lxqt_organizer_domain
        lxqt_organizer_storage_api
    PRIVATE
        Qt6::Concurrent
)

add_library(lxqt_organizer_services STATIC
    ${LXQT_ORGANIZER_SERVICES_SOURCES}
    ${LXQT_ORGANIZER_SERVICES_HEADERS}
)

target_include_directories(lxqt_organizer_services
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src/services
)

target_link_libraries(lxqt_organizer_services
    PUBLIC
        lxqt_organizer_domain
        lxqt_organizer_storage_api
    PRIVATE
        lxqt_organizer_storage
        Qt6::Concurrent
        lxqt
)

add_library(lxqt_organizer_ui_core INTERFACE)

target_sources(lxqt_organizer_ui_core
    INTERFACE
        ${LXQT_ORGANIZER_UI_CORE_HEADERS}
)

target_include_directories(lxqt_organizer_ui_core
    INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/core
)

target_link_libraries(lxqt_organizer_ui_core
    INTERFACE
        lxqt_organizer_domain
)

add_library(lxqt_organizer_ui_messages STATIC
    ${LXQT_ORGANIZER_UI_MESSAGES_SOURCES}
    ${LXQT_ORGANIZER_UI_MESSAGES_HEADERS}
)

target_include_directories(lxqt_organizer_ui_messages
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/messages
)

target_link_libraries(lxqt_organizer_ui_messages
    PUBLIC
        lxqt_organizer_storage_api
    PRIVATE
        Qt6::Widgets
)

add_library(lxqt_organizer_coordinators STATIC
    ${LXQT_ORGANIZER_COORDINATORS_SOURCES}
    ${LXQT_ORGANIZER_COORDINATORS_HEADERS}
)

target_include_directories(lxqt_organizer_coordinators
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src/coordinators
)

target_link_libraries(lxqt_organizer_coordinators
    PUBLIC
        lxqt_organizer_services
        lxqt_organizer_storage_api
        Qt6::Widgets
    PRIVATE
        Qt6::Concurrent
)

add_library(lxqt_organizer_ui_collection_utils STATIC
    ${LXQT_ORGANIZER_UI_COLLECTION_UTILS_SOURCES}
    ${LXQT_ORGANIZER_UI_COLLECTION_UTILS_HEADERS}
)

target_include_directories(lxqt_organizer_ui_collection_utils
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/collections
)

target_link_libraries(lxqt_organizer_ui_collection_utils
    PUBLIC
        lxqt_organizer_domain
        Qt6::Widgets
)

add_library(lxqt_organizer_ui_collections STATIC
    ${LXQT_ORGANIZER_UI_COLLECTIONS_SOURCES}
    ${LXQT_ORGANIZER_UI_COLLECTIONS_HEADERS}
    ${LXQT_ORGANIZER_UI_COLLECTIONS_FORMS}
)

target_include_directories(lxqt_organizer_ui_collections
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/collections
)

target_link_libraries(lxqt_organizer_ui_collections
    PUBLIC
        lxqt_organizer_services
        lxqt_organizer_ui_collection_utils
    PRIVATE
        Qt6::Widgets
        fm-qt6
)

add_library(lxqt_organizer_ui_widgets STATIC
    ${LXQT_ORGANIZER_UI_WIDGETS_SOURCES}
    ${LXQT_ORGANIZER_UI_WIDGETS_HEADERS}
)

target_include_directories(lxqt_organizer_ui_widgets
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/widgets
)

target_link_libraries(lxqt_organizer_ui_widgets
    PUBLIC
        lxqt_organizer_domain
        Qt6::Widgets
    PRIVATE
        lxqt_organizer_ui_collection_utils
)

add_library(lxqt_organizer_ui_models STATIC
    ${LXQT_ORGANIZER_UI_MODELS_SOURCES}
    ${LXQT_ORGANIZER_UI_MODELS_HEADERS}
)

target_include_directories(lxqt_organizer_ui_models
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/models
)

target_link_libraries(lxqt_organizer_ui_models
    PUBLIC
        lxqt_organizer_domain
        Qt6::Widgets
    PRIVATE
        lxqt_organizer_ui_collection_utils
)

add_library(lxqt_organizer_ui_dialogs STATIC
    ${LXQT_ORGANIZER_UI_DIALOGS_SOURCES}
    ${LXQT_ORGANIZER_UI_DIALOGS_HEADERS}
    ${LXQT_ORGANIZER_UI_DIALOGS_FORMS}
)

target_include_directories(lxqt_organizer_ui_dialogs
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/dialogs
)

target_link_libraries(lxqt_organizer_ui_dialogs
    PUBLIC
        lxqt_organizer_domain
        Qt6::Widgets
    PRIVATE
        lxqt_organizer_ui_widgets
)

add_library(lxqt_organizer_panes STATIC
    ${LXQT_ORGANIZER_PANES_SOURCES}
    ${LXQT_ORGANIZER_PANES_HEADERS}
    ${LXQT_ORGANIZER_PANES_FORMS}
)

target_include_directories(lxqt_organizer_panes
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src/panes
)

target_link_libraries(lxqt_organizer_panes
    PUBLIC
        lxqt_organizer_services
        lxqt_organizer_ui_collections
        lxqt_organizer_ui_core
        lxqt_organizer_ui_models
        Qt6::Widgets
    PRIVATE
        lxqt_organizer_coordinators
        lxqt_organizer_ui_dialogs
        lxqt_organizer_ui_messages
        lxqt_organizer_ui_widgets
)

add_library(lxqt_organizer_context STATIC
    ${LXQT_ORGANIZER_CONTEXT_SOURCES}
    ${LXQT_ORGANIZER_CONTEXT_HEADERS}
)

target_include_directories(lxqt_organizer_context
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src/app
)

target_link_libraries(lxqt_organizer_context
    PUBLIC
        lxqt_organizer_services
    PRIVATE
        lxqt_organizer_storage
)

add_library(lxqt_organizer_shell STATIC
    ${LXQT_ORGANIZER_SHELL_SOURCES}
    ${LXQT_ORGANIZER_SHELL_HEADERS}
    ${LXQT_ORGANIZER_SHELL_FORMS}
)

set_property(TARGET lxqt_organizer_shell
    PROPERTY AUTOUIC_SEARCH_PATHS
        ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/dialogs
)

target_include_directories(lxqt_organizer_shell
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src/shell
)

target_compile_definitions(lxqt_organizer_shell
    PRIVATE
        LXQT_ORGANIZER_VERSION="${LXQT_ORGANIZER_VERSION}"
)

target_link_libraries(lxqt_organizer_shell
    PUBLIC
        lxqt_organizer_context
        lxqt_organizer_coordinators
        lxqt_organizer_panes
        lxqt_organizer_ui_collections
        lxqt_organizer_ui_core
        lxqt_organizer_ui_models
        Qt6::Widgets
    PRIVATE
        lxqt_organizer_ui_dialogs
        lxqt_organizer_ui_messages
        lxqt_organizer_ui_widgets
        lxqt
)

foreach(layer_target
        lxqt_organizer_domain
        lxqt_organizer_storage_api
        lxqt_organizer_storage
        lxqt_organizer_services
        lxqt_organizer_ui_messages
        lxqt_organizer_coordinators
        lxqt_organizer_ui_collection_utils
        lxqt_organizer_ui_collections
        lxqt_organizer_ui_widgets
        lxqt_organizer_ui_models
        lxqt_organizer_ui_dialogs
        lxqt_organizer_panes
        lxqt_organizer_context
        lxqt_organizer_shell)
    set_property(TARGET ${layer_target} PROPERTY CXX_STANDARD 20)
    set_property(TARGET ${layer_target} PROPERTY CXX_STANDARD_REQUIRED ON)
endforeach()

add_executable(${PROJECT_NAME}
    ${LXQT_ORGANIZER_APP_SOURCES}
    ${LXQT_ORGANIZER_APP_HEADERS}
    ${LXQT_ORGANIZER_DBUS_SOURCES}
    ${LXQT_ORGANIZER_QM_FILES}
    ${LXQT_ORGANIZER_QM_LOADER}
    ${DESKTOP_FILES}
)

target_include_directories(${PROJECT_NAME}
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/app
        ${CMAKE_CURRENT_BINARY_DIR}
)

target_compile_definitions(${PROJECT_NAME}
    PRIVATE
        LXQT_ORGANIZER_VERSION="${LXQT_ORGANIZER_VERSION}"
)

set_property(TARGET ${PROJECT_NAME} PROPERTY CXX_STANDARD 20)
set_property(TARGET ${PROJECT_NAME} PROPERTY CXX_STANDARD_REQUIRED ON)

target_link_libraries(${PROJECT_NAME}
    PRIVATE
        lxqt_organizer_shell
        Qt6::Widgets
        Qt6::Concurrent
        Qt6::DBus
        Qt6::Svg
        fm-qt6
        lxqt
)

install(TARGETS ${PROJECT_NAME}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    COMPONENT Runtime
)
install(FILES src/icons/lxqt-organizer.svg
    DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/icons/hicolor/scalable/apps
    COMPONENT Runtime
)
install(FILES ${DESKTOP_FILES}
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
    COMPONENT Runtime
)
