/****************************************************************************
** Meta object code from reading C++ file 'radar3dwindow.h'
**
** Created by: The Qt Meta Object Compiler version 67 (Qt 5.14.0)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include <memory>
#include "../Radar3DViewer/radar3dwindow.h"
#include <QtCore/qbytearray.h>
#include <QtCore/qmetatype.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'radar3dwindow.h' doesn't include <QObject>."
#elif Q_MOC_OUTPUT_REVISION != 67
#error "This file was generated using the moc from 5.14.0. It"
#error "cannot be used with the include files from this version of Qt."
#error "(The moc has changed too much.)"
#endif

QT_BEGIN_MOC_NAMESPACE
QT_WARNING_PUSH
QT_WARNING_DISABLE_DEPRECATED
struct qt_meta_stringdata_Radar3DWindow_t {
    QByteArrayData data[9];
    char stringdata0[115];
};
#define QT_MOC_LITERAL(idx, ofs, len) \
    Q_STATIC_BYTE_ARRAY_DATA_HEADER_INITIALIZER_WITH_OFFSET(len, \
    qptrdiff(offsetof(qt_meta_stringdata_Radar3DWindow_t, stringdata0) + ofs \
        - idx * sizeof(QByteArrayData)) \
    )
static const qt_meta_stringdata_Radar3DWindow_t qt_meta_stringdata_Radar3DWindow = {
    {
QT_MOC_LITERAL(0, 0, 13), // "Radar3DWindow"
QT_MOC_LITERAL(1, 14, 17), // "componentSelected"
QT_MOC_LITERAL(2, 32, 0), // ""
QT_MOC_LITERAL(3, 33, 4), // "name"
QT_MOC_LITERAL(4, 38, 10), // "worldPoint"
QT_MOC_LITERAL(5, 49, 16), // "selectionCleared"
QT_MOC_LITERAL(6, 66, 18), // "onComponentClicked"
QT_MOC_LITERAL(7, 85, 23), // "Qt3DRender::QPickEvent*"
QT_MOC_LITERAL(8, 109, 5) // "event"

    },
    "Radar3DWindow\0componentSelected\0\0name\0"
    "worldPoint\0selectionCleared\0"
    "onComponentClicked\0Qt3DRender::QPickEvent*\0"
    "event"
};
#undef QT_MOC_LITERAL

static const uint qt_meta_data_Radar3DWindow[] = {

 // content:
       8,       // revision
       0,       // classname
       0,    0, // classinfo
       3,   14, // methods
       0,    0, // properties
       0,    0, // enums/sets
       0,    0, // constructors
       0,       // flags
       2,       // signalCount

 // signals: name, argc, parameters, tag, flags
       1,    2,   29,    2, 0x06 /* Public */,
       5,    0,   34,    2, 0x06 /* Public */,

 // slots: name, argc, parameters, tag, flags
       6,    1,   35,    2, 0x0a /* Public */,

 // signals: parameters
    QMetaType::Void, QMetaType::QString, QMetaType::QVector3D,    3,    4,
    QMetaType::Void,

 // slots: parameters
    QMetaType::Void, 0x80000000 | 7,    8,

       0        // eod
};

void Radar3DWindow::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    if (_c == QMetaObject::InvokeMetaMethod) {
        auto *_t = static_cast<Radar3DWindow *>(_o);
        Q_UNUSED(_t)
        switch (_id) {
        case 0: _t->componentSelected((*reinterpret_cast< const QString(*)>(_a[1])),(*reinterpret_cast< const QVector3D(*)>(_a[2]))); break;
        case 1: _t->selectionCleared(); break;
        case 2: _t->onComponentClicked((*reinterpret_cast< Qt3DRender::QPickEvent*(*)>(_a[1]))); break;
        default: ;
        }
    } else if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        switch (_id) {
        default: *reinterpret_cast<int*>(_a[0]) = -1; break;
        case 2:
            switch (*reinterpret_cast<int*>(_a[1])) {
            default: *reinterpret_cast<int*>(_a[0]) = -1; break;
            case 0:
                *reinterpret_cast<int*>(_a[0]) = qRegisterMetaType< Qt3DRender::QPickEvent* >(); break;
            }
            break;
        }
    } else if (_c == QMetaObject::IndexOfMethod) {
        int *result = reinterpret_cast<int *>(_a[0]);
        {
            using _t = void (Radar3DWindow::*)(const QString & , const QVector3D & );
            if (*reinterpret_cast<_t *>(_a[1]) == static_cast<_t>(&Radar3DWindow::componentSelected)) {
                *result = 0;
                return;
            }
        }
        {
            using _t = void (Radar3DWindow::*)();
            if (*reinterpret_cast<_t *>(_a[1]) == static_cast<_t>(&Radar3DWindow::selectionCleared)) {
                *result = 1;
                return;
            }
        }
    }
}

QT_INIT_METAOBJECT const QMetaObject Radar3DWindow::staticMetaObject = { {
    QMetaObject::SuperData::link<Qt3DExtras::Qt3DWindow::staticMetaObject>(),
    qt_meta_stringdata_Radar3DWindow.data,
    qt_meta_data_Radar3DWindow,
    qt_static_metacall,
    nullptr,
    nullptr
} };


const QMetaObject *Radar3DWindow::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *Radar3DWindow::qt_metacast(const char *_clname)
{
    if (!_clname) return nullptr;
    if (!strcmp(_clname, qt_meta_stringdata_Radar3DWindow.stringdata0))
        return static_cast<void*>(this);
    return Qt3DExtras::Qt3DWindow::qt_metacast(_clname);
}

int Radar3DWindow::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = Qt3DExtras::Qt3DWindow::qt_metacall(_c, _id, _a);
    if (_id < 0)
        return _id;
    if (_c == QMetaObject::InvokeMetaMethod) {
        if (_id < 3)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 3;
    } else if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        if (_id < 3)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 3;
    }
    return _id;
}

// SIGNAL 0
void Radar3DWindow::componentSelected(const QString & _t1, const QVector3D & _t2)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(std::addressof(_t1))), const_cast<void*>(reinterpret_cast<const void*>(std::addressof(_t2))) };
    QMetaObject::activate(this, &staticMetaObject, 0, _a);
}

// SIGNAL 1
void Radar3DWindow::selectionCleared()
{
    QMetaObject::activate(this, &staticMetaObject, 1, nullptr);
}
QT_WARNING_POP
QT_END_MOC_NAMESPACE
