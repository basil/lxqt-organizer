cmake_minimum_required(VERSION 3.18.0 FATAL_ERROR)

project(organizer)

set(ORGANIZER_VERSION 0.7.4)
set(LXQTBT_MINIMUM_VERSION 2.4.0)
set(LXQT_MINIMUM_VERSION 2.4.0)

option(UPDATE_TRANSLATIONS "Update source translation translations/*.ts files" OFF)

include(GNUInstallDirs)

find_package(lxqt2-build-tools ${LXQTBT_MINIMUM_VERSION} REQUIRED)
find_package(lxqt ${LXQT_MINIMUM_VERSION} REQUIRED)
find_package(Qt6 REQUIRED COMPONENTS Widgets Sql Xml Multimedia Svg LinguistTools)

include(LXQtConfigVars)
include(LXQtTranslateTs)
include(LXQtTranslateDesktop)
include(Qt6TranslationLoader)
include(LXQtPreventInSourceBuilds)
include(LXQtCompilerSettings NO_POLICY_SCOPE)

# LXQtCompilerSettings adds these, but organizer still uses foreach and
# implicit Qt string conversions in existing source.
remove_definitions(
    -DQT_NO_CAST_FROM_ASCII
    -DQT_NO_CAST_TO_ASCII
    -DQT_NO_URL_CAST_FROM_STRING
    -DQT_NO_CAST_FROM_BYTEARRAY
    -DQT_NO_FOREACH
)

message(STATUS "Building ${PROJECT_NAME} ${ORGANIZER_VERSION} with Qt ${Qt6_VERSION}")

add_definitions(-DORGANIZER_VERSION="${ORGANIZER_VERSION}")

# Headers carrying Q_OBJECT, fed to moc.
set(ORGANIZER_HEADERS
    src/dialogappointment.h
    src/dialogappointmentupdate.h
    src/dialogcontact.h
    src/dialogpreferences.h
    src/dialogrepeatappointment.h
    src/dialogupcomingbirthdays.h
    src/dialogupcomingschedule.h
    src/mainwindow.h
    src/proxymodelcontacts.h
)

set(ORGANIZER_SOURCES
    src/main.cpp
    src/mainwindow.cpp
    src/birthdaylistmodel.cpp
    src/contactmodel.cpp
    src/daylistmodel.cpp
    src/dbmanager.cpp
    src/dialogappointment.cpp
    src/dialogappointmentupdate.cpp
    src/dialogcontact.cpp
    src/dialogpreferences.cpp
    src/dialogrepeatappointment.cpp
    src/dialogupcomingbirthdays.cpp
    src/dialogupcomingschedule.cpp
    src/proxymodelcontacts.cpp
    src/schedulelistmodel.cpp
)

set(ORGANIZER_FORMS
    src/dialogappointment.ui
    src/dialogappointmentupdate.ui
    src/dialogcontact.ui
    src/dialogpreferences.ui
    src/dialogrepeatappointment.ui
    src/dialogupcomingbirthdays.ui
    src/dialogupcomingschedule.ui
    src/mainwindow.ui
)

set(ORGANIZER_RESOURCES
    src/icons.qrc
    src/sounds.qrc
)

set(ORGANIZER_TRANSLATIONS_INSTALL_DIR
    "${CMAKE_INSTALL_DATADIR}/${PROJECT_NAME}/translations"
)
set(ORGANIZER_TRANSLATIONS_LOADER_DIR
    "${CMAKE_INSTALL_FULL_DATADIR}/${PROJECT_NAME}/translations"
)

QT6_WRAP_UI(ORGANIZER_UI ${ORGANIZER_FORMS})
QT6_WRAP_CPP(ORGANIZER_MOC ${ORGANIZER_HEADERS})
QT6_ADD_RESOURCES(ORGANIZER_RCC ${ORGANIZER_RESOURCES})

lxqt_translate_ts(ORGANIZER_QM_FILES
    UPDATE_TRANSLATIONS ${UPDATE_TRANSLATIONS}
    SOURCES
        ${ORGANIZER_SOURCES}
        ${ORGANIZER_HEADERS}
        ${ORGANIZER_FORMS}
    TRANSLATION_DIR
        src/translations
    INSTALL_DIR
        "${ORGANIZER_TRANSLATIONS_INSTALL_DIR}"
)

qt6_translation_loader(
    ORGANIZER_QM_LOADER
    "${ORGANIZER_TRANSLATIONS_LOADER_DIR}"
    ${PROJECT_NAME}
)

lxqt_translate_desktop(DESKTOP_FILES
    SOURCES
        "${CMAKE_SOURCE_DIR}/organizer.desktop.in"
    TRANSLATION_DIR
        src/translations
    USE_YAML
)

include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_BINARY_DIR}
)

add_executable(${PROJECT_NAME}
    ${ORGANIZER_SOURCES}
    ${ORGANIZER_UI}
    ${ORGANIZER_MOC}
    ${ORGANIZER_RCC}
    ${ORGANIZER_QM_FILES}
    ${ORGANIZER_QM_LOADER}
    ${DESKTOP_FILES}
)

set_property(TARGET ${PROJECT_NAME} PROPERTY CXX_STANDARD 17)
set_property(TARGET ${PROJECT_NAME} PROPERTY CXX_STANDARD_REQUIRED ON)

target_link_libraries(${PROJECT_NAME}
    PRIVATE
        Qt6::Widgets
        Qt6::Sql
        Qt6::Xml
        Qt6::Multimedia
        Qt6::Svg
        lxqt
)

install(TARGETS ${PROJECT_NAME}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    COMPONENT Runtime
)
install(FILES src/icons/organizer.svg
    DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/icons/hicolor/scalable/apps
    COMPONENT Runtime
)
install(FILES ${DESKTOP_FILES}
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
    COMPONENT Runtime
)
