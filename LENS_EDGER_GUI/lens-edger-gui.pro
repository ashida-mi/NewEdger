QT += core gui multimedia serialport

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

# Platform-specific library configurations
win32 {
    QT += opengl openglwidgets core5compat
    LIBS += -LC:/Qt/6.9.1/mingw_64/bin -lfreeglut -lopengl32 -lglu32
}
unix:!android {
    LIBS += -lGL -lGLU
    # Check if building on Raspberry Pi
    #exists(/sys/firmware/devicetree/base/model) {
        message("Building for Raspberry Pi")
        LIBS += -lwiringPi
        DEFINES += RASPBERRY_PI
        # Raspberry Pi-specific settings
        #QMAKE_CXXFLAGS += -march=armv7-a -mtune=cortex-a7
        QMAKE_CXXFLAGS += -O3
        QMAKE_LFLAGS += -lwiringPiDev  # Additional wiringPi library for advanced GPIO features
        INCLUDEPATH += /usr/include/wiringPi
    #}
}

CONFIG += c++17
contains(CONFIG, debug) {
    SUBDIR=debug
    TARGET = build/bin/lens-edger-guiD
} else {
    SUBDIR=release
    TARGET = build/bin/lens-edger-gui
}
DEST_DIR=bin

TEMP_DIR = build/$$SUBDIR

OBJECTS_DIR = $$TEMP_DIR/.obj
MOC_DIR = $$TEMP_DIR/.moc
RCC_DIR = $$TEMP_DIR/.qrc
UI_DIR = $$TEMP_DIR/.ui

# You can make your code fail to compile if it uses deprecated APIs.
# In order to do so, uncomment the following line.
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000    # disables all the APIs deprecated before Qt 6.0.0

SOURCES += \
    src/comm/vcatracerhandler.cpp \
    src/global.cpp \
    src/gui/addnewjobdlg.cpp \
    src/gui/alignmentdlg.cpp \
    src/gui/clickablelabel.cpp \
    src/gui/customlabel.cpp \
    src/gui/lens2dviewer.cpp \
    src/gui/lens3dpreviewer.cpp \
    src/gui/lenseditor3d.cpp \
    src/gui/numpadpopup.cpp \
    src/gui/settings.cpp \
    src/gui/toastwidget.cpp \
    src/gui/tool.cpp \
    src/mecha/base64.cpp \
    src/mecha/mecha.cpp \
    src/utils/alignmentdb.cpp \
    src/utils/jsonfilehandler.cpp \
    src/utils/lensdatahandler.cpp \
    src/utils/jobdb.cpp \
    src/gui/jobtable.cpp \
    src/gui/keyboard.cpp \
    src/gui/lenseditor.cpp \
    src/gui/loadingscreen.cpp \
    src/gui/numpad.cpp \
    src/gui/pixmapdropdown.cpp \
    src/gui/mainwindow.cpp \
    src/comm/mcucommandhandler.cpp \
    src/comm/workers.cpp \
    src/utils/lensdatahandler3d.cpp \
    src/main.cpp \
    src/utils/mecha_action.cpp \
    src/utils/settingdb.cpp \
    src/utils/tooldb.cpp \
    src/utils/utils.cpp \
    src/utils/utoolpath.cpp \

HEADERS += \
    src/comm/vcatracerhandler.h \
    src/global.h \
    src/gui/addnewjobdlg.h \
    src/gui/alignmentdlg.h \
    src/gui/clickablelabel.h \
    src/gui/customlabel.h \
    src/gui/lens2dviewer.h \
    src/gui/lens3dpreviewer.h \
    src/gui/lenseditor3d.h \
    src/gui/numpadpopup.h \
    src/gui/settings.h \
    src/gui/toastwidget.h \
    src/gui/tool.h \
    src/mecha/base64.h \
    src/mecha/cmif.h \
    src/mecha/mecha.h \
    src/utils/alignmentdb.h \
    src/utils/jsonfilehandler.h \
    src/utils/lensdatahandler.h \
    src/utils/jobdb.h \
    src/gui/jobtable.h \
    src/gui/keyboard.h \
    src/gui/lenseditor.h \
    src/gui/loadingscreen.h \
    src/gui/mainwindow.h \
    src/gui/numpad.h \
    src/gui/pixmapdropdown.h \
    src/comm/mcucommandhandler.h \
    src/comm/workers.h \
    src/utils/lensdatahandler3d.h \
    src/utils/mecha_action.h \
    src/utils/settingdb.h \
    src/utils/tooldb.h \
    src/utils/utils.h \
    src/utils/utoolpath.h \
    src/utils/toolcutparam.h \

FORMS += \
    ui/addnewjobdlg.ui \
    ui/alignmentdlg.ui \
    ui/detail.ui \
    ui/keyboard.ui \
    ui/lens_2d_editor.ui \
    ui/lens_3d_editor.ui \
    ui/loading_widget.ui \
    ui/mainform.ui \
    ui/numpad.ui \
    ui/settings.ui \
    ui/table.ui \
    ui/tool.ui \
    ui/toolproperty.ui

TRANSLATIONS += \
    translate/en_US.ts
CONFIG += lrelease
CONFIG += embed_translations

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target

RESOURCES += \
    assets/resources.qrc

