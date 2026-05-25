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
set(LXQTBT_MINIMUM_VERSION "2.4.0")
set(LXQT_MINIMUM_VERSION "2.4.0")
set(LIBFMQT_MINIMUM_VERSION "2.4.0")
set(QT_MINIMUM_VERSION "6.6.0")

find_package(lxqt2-build-tools ${LXQTBT_MINIMUM_VERSION} REQUIRED)
find_package(lxqt ${LXQT_MINIMUM_VERSION} REQUIRED)
find_package(fm-qt6 ${LIBFMQT_MINIMUM_VERSION} REQUIRED)
find_package(Qt6 ${QT_MINIMUM_VERSION} REQUIRED COMPONENTS Widgets Concurrent DBus Xml Multimedia PrintSupport Svg LinguistTools)
find_package(KF6CalendarCore REQUIRED)
find_package(KF6Contacts REQUIRED)

include(GNUInstallDirs)
include(LXQtPreventInSourceBuilds)
include(LXQtCompilerSettings NO_POLICY_SCOPE)
include(LXQtTranslateTs)
include(LXQtTranslateDesktop)
include(Qt6TranslationLoader)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

message(STATUS "Building ${PROJECT_NAME} ${LXQT_ORGANIZER_VERSION} with Qt ${Qt6_VERSION}")

set(LXQT_ORGANIZER_HEADERS
    src/addressbookrepository.h
    src/appointmentcommands.h
    src/appointmentoccurrences.h
    src/appointmentreader.h
    src/appointmentservice.h
    src/appointmentxml.h
    src/calendarcontroller.h
    src/calendardisplaysnapshot.h
    src/calendareditordata.h
    src/calendareditormapper.h
    src/calendaritemstore.h
    src/calendarobjectrepository.h
    src/calendarobjectutils.h
    src/calendarrecurrence.h
    src/calendarsnapshot.h
    src/calendarsnapshot_p.h
    src/calendarutils.h
    src/collectioncatalog.h
    src/collectionconfigstore.h
    src/collectiondiscovery.h
    src/collectionhealthservice.h
    src/collectionpicker.h
    src/collectionservice.h
    src/collectionsourcemodel.h
    src/collectionsourcepage.h
    src/collectiontypes.h
    src/collectionuiutils.h
    src/collectionutils.h
    src/contactcontroller.h
    src/contacteditordata.h
    src/contacteditormapper.h
    src/contactobjectutils.h
    src/contactservice.h
    src/contactsnapshot.h
    src/contactutils.h
    src/daytimelinewidget.h
    src/dialogaccounts.h
    src/dialogaccountsource.h
    src/dialogappointment.h
    src/dialogcontact.h
    src/dialogpreferences.h
    src/dialogtask.h
    src/dialogupcomingbirthdays.h
    src/dialogupcomingschedule.h
    src/eventpatcher.h
    src/holiday.h
    src/icalendar.h
    src/incidenceeditorwidgets.h
    src/itemidentity.h
    src/itemstore.h
    src/lxqtorganizerapplication.h
    src/mainwindow.h
    src/monthcalendarwidget.h
    src/organizerapplicationcontext.h
    src/organizerimportexport.h
    src/preferences.h
    src/printdialog.h
    src/printoutput.h
    src/printrenderer.h
    src/proxymodelcontacts.h
    src/recurrenceservice.h
    src/remindercontroller.h
    src/reminderservice.h
    src/reminderwindow.h
    src/reportbuilder.h
    src/schedulereportrange.h
    src/sidepaneldelegate.h
    src/storageoperationresult.h
    src/taskcontroller.h
    src/tasklistmodel.h
    src/taskservice.h
    src/trayiconcontroller.h
    src/vcard.h
    src/vdir.h
    src/vdirchangemonitor.h
    src/vdirioscheduler.h
    src/vdiritemrepository.h
)

set(LXQT_ORGANIZER_SOURCES
    src/main.cpp
    src/mainwindow.cpp
    src/addressbookrepository.cpp
    src/alarmencoding.cpp
    src/appointmentoccurrences.cpp
    src/appointmentreader.cpp
    src/appointmentservice.cpp
    src/appointmentxml.cpp
    src/birthdaylistmodel.cpp
    src/calendarcontroller.cpp
    src/calendareditormapper.cpp
    src/calendaritemstore.cpp
    src/calendarobjectrepository.cpp
    src/calendarobjectutils.cpp
    src/calendarsnapshot.cpp
    src/calendarutils.cpp
    src/collectioncatalog.cpp
    src/collectionconfigstore.cpp
    src/collectiondiscovery.cpp
    src/collectionhealthservice.cpp
    src/collectionpicker.cpp
    src/collectionservice.cpp
    src/collectionsourcedelegate.cpp
    src/collectionsourcemodel.cpp
    src/collectionsourcepage.cpp
    src/collectionuiutils.cpp
    src/collectionutils.cpp
    src/contactcontroller.cpp
    src/contacteditormapper.cpp
    src/contactmodel.cpp
    src/contactobjectutils.cpp
    src/contactservice.cpp
    src/contactsnapshot.cpp
    src/contactutils.cpp
    src/daytimelinewidget.cpp
    src/dialogaccounts.cpp
    src/dialogaccountsource.cpp
    src/dialogappointment.cpp
    src/dialogcontact.cpp
    src/dialogpreferences.cpp
    src/dialogtask.cpp
    src/dialogupcomingbirthdays.cpp
    src/dialogupcomingschedule.cpp
    src/eventpatcher.cpp
    src/icalendar.cpp
    src/incidenceeditorwidgets.cpp
    src/incidencefields.cpp
    src/lxqtorganizerapplication.cpp
    src/monthcalendarwidget.cpp
    src/organizerapplicationcontext.cpp
    src/organizerimportexport.cpp
    src/printdialog.cpp
    src/printoutput.cpp
    src/printrenderer.cpp
    src/proxymodelcontacts.cpp
    src/recurrenceservice.cpp
    src/remindercontroller.cpp
    src/reminderservice.cpp
    src/reminderwindow.cpp
    src/reportbuilder.cpp
    src/schedulereportrange.cpp
    src/sidepaneldelegate.cpp
    src/storageoperationresult.cpp
    src/taskcontroller.cpp
    src/tasklistmodel.cpp
    src/taskservice.cpp
    src/trayiconcontroller.cpp
    src/timezoneutils.cpp
    src/vcard.cpp
    src/vdir.cpp
    src/vdirchangemonitor.cpp
    src/vdirioscheduler.cpp
    src/vdiritemrepository.cpp
)

set(LXQT_ORGANIZER_FORMS
    src/aboutdialog.ui
    src/collectionmetadatadialog.ui
    src/collectionsourcepage.ui
    src/dialogaccountsource.ui
    src/dialogaccounts.ui
    src/dialogappointment.ui
    src/dialogcontact.ui
    src/dialogpreferences.ui
    src/dialogtask.ui
    src/dialogupcomingbirthdays.ui
    src/dialogupcomingschedule.ui
    src/mainwindow.ui
    src/printdialog.ui
    src/recurrenceeditor.ui
    src/reminderwindow.ui
    src/reportprintdialog.ui
)

set(LXQT_ORGANIZER_RESOURCES
    src/sounds.qrc
)

qt6_add_dbus_adaptor(LXQT_ORGANIZER_DBUS_SOURCES
    src/org.lxqt.LXQtOrganizer.Application.xml
    src/lxqtorganizerapplication.h
    LXQtOrganizerApplication
    lxqtorganizerapplicationadaptor
    LXQtOrganizerApplicationAdaptor
)
set_property(SOURCE ${LXQT_ORGANIZER_DBUS_SOURCES} PROPERTY SKIP_AUTOGEN ON)

# Translations **********************************
lxqt_translate_ts(LXQT_ORGANIZER_QM_FILES
    UPDATE_TRANSLATIONS ${UPDATE_TRANSLATIONS}
    SOURCES
        ${LXQT_ORGANIZER_SOURCES}
        ${LXQT_ORGANIZER_HEADERS}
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

add_executable(${PROJECT_NAME}
    ${LXQT_ORGANIZER_SOURCES}
    ${LXQT_ORGANIZER_HEADERS}
    ${LXQT_ORGANIZER_FORMS}
    ${LXQT_ORGANIZER_RESOURCES}
    ${LXQT_ORGANIZER_DBUS_SOURCES}
    ${LXQT_ORGANIZER_QM_FILES}
    ${LXQT_ORGANIZER_QM_LOADER}
    ${DESKTOP_FILES}
)

target_include_directories(${PROJECT_NAME}
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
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
        Qt6::Widgets
        Qt6::Concurrent
        Qt6::DBus
        Qt6::Xml
        Qt6::Multimedia
        Qt6::PrintSupport
        Qt6::Svg
        KF6::CalendarCore
        KF6::Contacts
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
