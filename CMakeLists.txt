cmake_minimum_required(VERSION 3.21)

file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" UQPORTAL_VERSION LIMIT_COUNT 1)
project(uqportal VERSION ${UQPORTAL_VERSION} LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

option(UQPORTAL_TESTS "Build the core tests" ON)

find_package(Qt6 6.9 REQUIRED COMPONENTS Core Concurrent Gui Svg DBus Qml Quick QuickControls2)
qt_standard_project_setup(REQUIRES 6.5)
# GIO talks to gvfs for network folders (src/core/network.cpp); Qt already needs GLib.
find_package(PkgConfig REQUIRED)
pkg_check_modules(GIO REQUIRED IMPORTED_TARGET gio-2.0)
# libcups lists printers and sends print jobs (src/core/cupsprint.cpp). Not pkg-config: Arch
# ships cups.pc with the CUPS server, not with libcups.
find_package(Cups REQUIRED)
# libarchive reads archives in this process, to show what is in them (src/core/archivefs.cpp).
pkg_check_modules(LIBARCHIVE REQUIRED IMPORTED_TARGET libarchive)

# Everything without a window: the request and results vardicts, the folder model, places,
# desktop entries, settings, portals.conf and the CLI. The tests use only this.
add_library(uqportal_core STATIC
    src/core/request.cpp src/core/request.h
    src/core/access.cpp src/core/access.h
    src/core/email.cpp src/core/email.h
    src/core/account.cpp src/core/account.h
    src/core/launcher.cpp src/core/launcher.h
    src/core/printsettings.cpp src/core/printsettings.h
    src/core/cupsprint.cpp src/core/cupsprint.h
    src/core/portalconf.cpp src/core/portalconf.h
    src/core/config.cpp src/core/config.h
    src/core/apps.cpp src/core/apps.h
    src/core/desktopfile.cpp src/core/desktopfile.h
    src/core/execline.cpp src/core/execline.h
    src/core/terminal.cpp src/core/terminal.h
    src/core/mimeapps.cpp src/core/mimeapps.h
    src/core/servicemenus.cpp src/core/servicemenus.h
    src/core/opener.cpp src/core/opener.h
    src/core/places.cpp src/core/places.h
    src/core/foldermodel.cpp src/core/foldermodel.h src/core/sorting.cpp src/core/folderbranches.cpp
    src/core/narrow.cpp src/core/narrow.h src/core/media.cpp src/core/media.h src/core/folderlook.cpp src/core/folderlook.h src/core/keeps.cpp src/core/keeps.h
    src/core/driveimages.cpp src/core/servers.cpp src/core/servers.h src/core/network_more.cpp src/core/sendto.cpp src/core/sendto.h
    src/core/recentfolders.cpp src/core/recentfolders.h
    src/core/rowmodel.cpp src/core/rowmodel.h src/core/groups.cpp src/core/groups.h
    src/core/views.cpp src/core/views.h src/core/foldersizes.cpp src/core/foldersizes.h
    src/core/folderloader.cpp src/core/folderloader.h
    src/core/insidesearch.cpp src/core/insidesearch.h
    src/core/mounts.cpp src/core/mounts.h
    src/core/thumbnails.cpp src/core/thumbnails.h
    src/core/romart.cpp src/core/romart.h src/core/romfile.cpp src/core/romfile.h
    src/core/recent.cpp src/core/recent.h src/core/changed.h
    src/core/cli.cpp src/core/cli.h
    src/core/launch.cpp src/core/launch.h
    src/core/fileops.cpp src/core/fileops.h
    src/core/transfer.cpp src/core/transfer.h
    src/core/transferkeep.cpp src/core/transferkeep.h
    src/core/journal.cpp src/core/journal.h
    src/core/packing.cpp src/core/packing.h
    src/core/archivefs.cpp src/core/archivefs.h src/core/archivefs_p.h src/core/archiveunpack.cpp
    src/core/trash.cpp src/core/trash.h src/core/removal.cpp src/core/removal.h
    src/core/props.cpp src/core/props.h
    src/core/versions.cpp src/core/versions.h
    src/core/dirtree.cpp src/core/dirtree.h
    src/core/jobs.cpp src/core/jobs_changes.cpp src/core/jobs.h
    src/core/drivelist.cpp src/core/drivelist.h
    src/core/drives.cpp src/core/drivetools.cpp src/core/drives.h src/core/udisks.h
    src/core/network.cpp src/core/network.h
    src/core/admin.cpp src/core/admin.h
    src/core/scan.cpp src/core/scan.h
    src/core/winapps.cpp src/core/winapps.h
    src/core/menuprovider.cpp src/core/menuprovider.h
    src/core/uqtheme.cpp src/core/uqtheme.h
    src/core/uqdiag.cpp src/core/uqdiag.h
)
target_include_directories(uqportal_core PUBLIC src/core)
target_compile_definitions(uqportal_core PUBLIC UQPORTAL_VERSION="${PROJECT_VERSION}")
target_link_libraries(uqportal_core PUBLIC Qt6::Core Qt6::Concurrent Qt6::DBus Qt6::Gui PRIVATE Qt6::Svg PkgConfig::GIO PkgConfig::LIBARCHIVE Cups::Cups)

qt_add_executable(uqportal
    src/main.cpp
    src/uqwheel_quick.cpp src/uqwheel.h
    src/ui/service.cpp src/ui/service.h
    src/ui/service_access.cpp src/ui/service_email.cpp src/ui/service_account.cpp src/ui/service_launcher.cpp
    src/ui/service_print.cpp
    src/ui/dialogs.cpp src/ui/dialogs.h
    src/ui/manager.cpp src/ui/manager.h
    src/ui/iconprovider.h src/ui/thumbprovider.h
    src/ui/clipboard.cpp src/ui/clipboard.h
)
target_include_directories(uqportal PRIVATE src/ui)

# What pkexec starts for a change in an administrator's folder (src/core/admin.h).
add_executable(uqportal-admin src/admin_main.cpp)
target_link_libraries(uqportal-admin PRIVATE uqportal_core)

# Must be set before the module is defined, or qmldir lists Theme as a plain type.
set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(uqportal
    URI UqPortal
    VERSION 1.0
    QML_FILES
        qml/Theme.qml qml/UqThemeBase.qml qml/UqPick.qml qml/UqCopy.qml qml/UqTapArea.qml qml/UqFocusRing.qml qml/logic.js qml/columns.js qml/side.js qml/work.js qml/naming.js qml/extras.js
        qml/Btn.qml qml/Field.qml qml/Txt.qml qml/UqCombo.qml qml/KeysHelp.qml
        qml/UqScrollBar.qml qml/UqScrollView.qml
        qml/FileDialog.qml qml/Pane.qml qml/TopBar.qml qml/PathCrumbs.qml qml/ViewMenu.qml qml/ViewIcons.qml qml/SettingsPopup.qml qml/ThemedSwitch.qml qml/UqChangedMark.qml
        qml/UqMenu.qml qml/UqMenuItem.qml qml/NamePopup.qml qml/FileActions.qml
        qml/ConflictPopup.qml qml/JobBar.qml qml/PassPopup.qml
        qml/Sidebar.qml qml/FolderTree.qml qml/ParentColumns.qml qml/DriveMenu.qml qml/PlaceMenu.qml qml/SideHandle.qml qml/Band.qml qml/FormatPopup.qml qml/FileList.qml qml/FileCell.qml qml/ColumnHead.qml qml/Thumb.qml qml/HoverTip.qml qml/SpecialMenus.qml qml/MoreActions.qml qml/ActionKeysPopup.qml qml/Footer.qml
        qml/AppDialog.qml qml/AccessDialog.qml qml/AccountDialog.qml qml/LauncherDialog.qml qml/PrintDialog.qml
        qml/Manager.qml qml/TabStrip.qml qml/TabSession.qml qml/StatusBar.qml qml/ConfirmPopup.qml qml/PropsPopup.qml qml/PropsAccess.qml qml/PropsSums.qml qml/PropsVersions.qml
        qml/AppsMenu.qml qml/HistoryMenu.qml qml/DropChoice.qml qml/Everyday.qml qml/NarrowBar.qml qml/LookPlayer.qml qml/PropsLook.qml qml/MenuChoice.qml qml/NetPlaces.qml qml/AppPick.qml qml/SendMenu.qml qml/WindowsMenu.qml qml/ProviderMenu.qml qml/PlanPopup.qml qml/GitDot.qml qml/RenamePopup.qml qml/NetPopup.qml qml/QuickLook.qml
)

target_link_libraries(uqportal PRIVATE uqportal_core Qt6::Gui Qt6::DBus Qt6::Qml Qt6::Quick Qt6::QuickControls2)

if(UQPORTAL_TESTS)
    enable_testing()
    find_package(Qt6 REQUIRED COMPONENTS Test)
    foreach(t request access email account launcher printsettings portalconf config apps places foldermodel rowmodel groups views actionkeys mounts thumbnails romart recent cli launch trash props versions execline terminal mimeapps servicemenus fileops transfer keeping archive archivefs jobs everyday finding looking reaching drives network admin scan insidesearch winapps menuprovider foldersizes)
        add_executable(tst_${t} tests/core/tst_${t}.cpp)
        target_link_libraries(tst_${t} PRIVATE uqportal_core Qt6::Test)
        add_test(NAME ${t} COMMAND tst_${t})
        set_tests_properties(${t} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    endforeach()
    # Runs the uqportal binary itself against a compositor that has gone.
    add_executable(tst_noscreen tests/core/tst_noscreen.cpp)
    target_link_libraries(tst_noscreen PRIVATE Qt6::Core Qt6::Test)
    add_test(NAME noscreen COMMAND tst_noscreen)
    set_tests_properties(noscreen PROPERTIES ENVIRONMENT "UQPORTAL_BIN=$<TARGET_FILE:uqportal>")
endif()

include(GNUInstallDirs)
install(TARGETS uqportal RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(TARGETS uqportal-admin RUNTIME DESTINATION lib/uqportal)
set(UQPORTAL_ADMIN_PATH "${CMAKE_INSTALL_PREFIX}/lib/uqportal/uqportal-admin")
configure_file(data/io.github.asafelobotomy.uqportal.admin.policy.in io.github.asafelobotomy.uqportal.admin.policy @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/io.github.asafelobotomy.uqportal.admin.policy DESTINATION ${CMAKE_INSTALL_DATADIR}/polkit-1/actions)
install(FILES data/uq.portal DESTINATION ${CMAKE_INSTALL_DATADIR}/xdg-desktop-portal/portals)
install(FILES data/org.freedesktop.impl.portal.desktop.uq.service data/io.github.asafelobotomy.uqportal.FileManager1.service DESTINATION ${CMAKE_INSTALL_DATADIR}/dbus-1/services)
install(FILES data/uqportal.service DESTINATION ${CMAKE_INSTALL_PREFIX}/lib/systemd/user)
install(FILES data/io.github.asafelobotomy.uqportal.desktop data/io.github.asafelobotomy.uqportal.files.desktop
        data/io.github.asafelobotomy.uqportal.archives.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES icons/io.github.asafelobotomy.uqportal.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES uq/diag/uqportal.toml DESTINATION ${CMAKE_INSTALL_DATADIR}/uq/diag)
install(DIRECTORY uq/pages/uqportal/ DESTINATION ${CMAKE_INSTALL_DATADIR}/uq/settings/pages/uqportal)
