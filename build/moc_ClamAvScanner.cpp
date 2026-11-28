/****************************************************************************
** Meta object code from reading C++ file 'ClamAvScanner.h'
**
** Created by: The Qt Meta Object Compiler version 69 (Qt 6.12.1)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include "../src/core/ClamAvScanner.h"
#include <QtCore/qmetatype.h>

#include <QtCore/qtmochelpers.h>

#include <memory>


#include <QtCore/qxptype_traits.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'ClamAvScanner.h' doesn't include <QObject>."
#elif Q_MOC_OUTPUT_REVISION != 69
#error "This file was generated using the moc from 6.12.1. It"
#error "cannot be used with the include files from this version of Qt."
#error "(The moc has changed too much.)"
#endif

#ifndef Q_CONSTINIT
#define Q_CONSTINIT
#endif

QT_WARNING_PUSH
QT_WARNING_DISABLE_DEPRECATED
QT_WARNING_DISABLE_GCC("-Wuseless-cast")
namespace {
struct qt_meta_tag_ZN6osprey13ClamAvScannerE_t {};
} // unnamed namespace

template <> constexpr inline auto osprey::ClamAvScanner::qt_create_metaobjectdata<qt_meta_tag_ZN6osprey13ClamAvScannerE_t>()
{
    namespace QMC = QtMocConstants;
    QtMocHelpers::StringRefStorage qt_stringData {
        "osprey::ClamAvScanner",
        "logMessage",
        "",
        "msg",
        "fileScanned",
        "filePath",
        "findingDetected",
        "osprey::Finding",
        "finding",
        "scanFinished",
        "exitCode",
        "crashed",
        "updateFinished",
        "success",
        "status"
    };

    QtMocHelpers::UintData qt_methods {
        // Signal 'logMessage'
        QtMocHelpers::SignalData<void(const QString &)>(1, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 3 },
        }}),
        // Signal 'fileScanned'
        QtMocHelpers::SignalData<void(const QString &)>(4, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 5 },
        }}),
        // Signal 'findingDetected'
        QtMocHelpers::SignalData<void(const osprey::Finding &)>(6, 2, QMC::AccessPublic, QMetaType::Void, {{
            { 0x80000000 | 7, 8 },
        }}),
        // Signal 'scanFinished'
        QtMocHelpers::SignalData<void(int, bool)>(9, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::Int, 10 }, { QMetaType::Bool, 11 },
        }}),
        // Signal 'updateFinished'
        QtMocHelpers::SignalData<void(bool, const QString &)>(12, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::Bool, 13 }, { QMetaType::QString, 14 },
        }}),
    };
    QtMocHelpers::UintData qt_properties {
    };
    QtMocHelpers::UintData qt_enums {
    };
    return QtMocHelpers::metaObjectData<ClamAvScanner, qt_meta_tag_ZN6osprey13ClamAvScannerE_t>(QMC::MetaObjectFlag{}, qt_stringData,
            qt_methods, qt_properties, qt_enums);
}
Q_CONSTINIT const QMetaObject osprey::ClamAvScanner::staticMetaObject = { {
    QMetaObject::SuperData::link<QObject::staticMetaObject>(),
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN6osprey13ClamAvScannerE_t>.stringdata,
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN6osprey13ClamAvScannerE_t>.data,
    qt_static_metacall,
    nullptr,
    qt_staticMetaObjectRelocatingContent<qt_meta_tag_ZN6osprey13ClamAvScannerE_t>.metaTypes,
    nullptr
} };

void osprey::ClamAvScanner::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    auto *_t = static_cast<ClamAvScanner *>(_o);
    if (_c == QMetaObject::InvokeMetaMethod) {
        switch (_id) {
        case 0: _t->logMessage((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1]))); break;
        case 1: _t->fileScanned((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1]))); break;
        case 2: _t->findingDetected((*reinterpret_cast<std::add_pointer_t<osprey::Finding>>(_a[1]))); break;
        case 3: _t->scanFinished((*reinterpret_cast<std::add_pointer_t<int>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<bool>>(_a[2]))); break;
        case 4: _t->updateFinished((*reinterpret_cast<std::add_pointer_t<bool>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2]))); break;
        default: ;
        }
    }
    if (_c == QMetaObject::IndexOfMethod) {
        if (QtMocHelpers::indexOfMethod<void (ClamAvScanner::*)(const QString & )>(_a, &ClamAvScanner::logMessage, 0))
            return;
        if (QtMocHelpers::indexOfMethod<void (ClamAvScanner::*)(const QString & )>(_a, &ClamAvScanner::fileScanned, 1))
            return;
        if (QtMocHelpers::indexOfMethod<void (ClamAvScanner::*)(const osprey::Finding & )>(_a, &ClamAvScanner::findingDetected, 2))
            return;
        if (QtMocHelpers::indexOfMethod<void (ClamAvScanner::*)(int , bool )>(_a, &ClamAvScanner::scanFinished, 3))
            return;
        if (QtMocHelpers::indexOfMethod<void (ClamAvScanner::*)(bool , const QString & )>(_a, &ClamAvScanner::updateFinished, 4))
            return;
    }
}

const QMetaObject *osprey::ClamAvScanner::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *osprey::ClamAvScanner::qt_metacast(const char *_clname)
{
    if (!_clname) return nullptr;
    if (!strcmp(_clname, qt_staticMetaObjectStaticContent<qt_meta_tag_ZN6osprey13ClamAvScannerE_t>.strings))
        return static_cast<void*>(this);
    return QObject::qt_metacast(_clname);
}

int osprey::ClamAvScanner::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = QObject::qt_metacall(_c, _id, _a);
    if (_id < 0)
        return _id;
    if (_c == QMetaObject::InvokeMetaMethod) {
        if (_id < 5)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 5;
    }
    if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        if (_id < 5)
            *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType();
        _id -= 5;
    }
    return _id;
}

// SIGNAL 0
void osprey::ClamAvScanner::logMessage(const QString & _t1)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 0, nullptr, _t1);
}

// SIGNAL 1
void osprey::ClamAvScanner::fileScanned(const QString & _t1)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 1, nullptr, _t1);
}

// SIGNAL 2
void osprey::ClamAvScanner::findingDetected(const osprey::Finding & _t1)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 2, nullptr, _t1);
}

// SIGNAL 3
void osprey::ClamAvScanner::scanFinished(int _t1, bool _t2)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 3, nullptr, _t1, _t2);
}

// SIGNAL 4
void osprey::ClamAvScanner::updateFinished(bool _t1, const QString & _t2)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 4, nullptr, _t1, _t2);
}
QT_WARNING_POP
