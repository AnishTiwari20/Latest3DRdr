
QT += core network
QT -= gui

TEMPLATE = app
TARGET = CMSPhysicsSimulationModel

CONFIG += console c++11
CONFIG -= app_bundle

SOURCES += \
    main.cpp \
    cmshttpserver.cpp \
    cmsrestclient.cpp \
    cmsphysics.cpp \
    cmsparameterdata.cpp \
    cmsenvironmentalphysics.cpp \
    cmsfaultsimulator.cpp \
    cmsjsonprocessor.cpp \
    cmsphysicssimulatormodel.cpp

HEADERS += \
    cmshttpserver.h \
    cmsrestclient.h \
    cmsphysics.h \
    cmsparameterdata.h \
    cmsenvironmentalphysics.h \
    cmsfaultsimulator.h \
    cmsjsonprocessor.h \
    cmsphysicssimulatormodel.h

DISTFILES += \
    cmsparameter_threshold.json
