// Copyright (C) 2018 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only
// Qt-Security score:significant reason:default

#ifndef QCOLORTRC_P_H
#define QCOLORTRC_P_H

//
//  W A R N I N G
//  -------------
//
// This file is not part of the Qt API.  It exists purely as an
// implementation detail.  This header file may change from version to
// version without notice, or even be removed.
//
// We mean it.
//

#include <QtGui/private/qtguiglobal_p.h>
#include "qcolortransferfunction_p.h"
#include "qcolortransfergeneric_p.h"
#include "qcolortransfertable_p.h"

#include <variant>

QT_BEGIN_NAMESPACE

// Defines a TRC (Tone Reproduction Curve)
class Q_GUI_EXPORT QColorTrc
{
public:
    QColorTrc() = default;
    Q_IMPLICIT QColorTrc(const QColorTransferFunction &fun) : m_data(fun) { }
    Q_IMPLICIT QColorTrc(const QColorTransferTable &table) : m_data(table) { }
    Q_IMPLICIT QColorTrc(const QColorTransferGenericFunction &hdr) : m_data(hdr) { }
    Q_IMPLICIT QColorTrc(QColorTransferFunction &&fun) noexcept : m_data(std::move(fun)) { }
    Q_IMPLICIT QColorTrc(QColorTransferTable &&table) noexcept : m_data(std::move(table)) { }
    Q_IMPLICIT QColorTrc(QColorTransferGenericFunction &&hdr) noexcept : m_data(std::move(hdr)) { }

    // Must match the order of alternatives in m_data
    enum class Type : uint8_t {
        Uninitialized,
        ParameterizedFunction,
        GenericFunction,
        Table,
    };

    bool isIdentity() const
    {
        switch (type()) {
        case Type::ParameterizedFunction:
            return fun().isIdentity();
        case Type::Table:
            return table().isIdentity();
        case Type::GenericFunction:
        case Type::Uninitialized:
            break;
        }
        return false;
    }
    bool isValid() const noexcept
    {
        return type() != Type::Uninitialized;
    }
    float apply(float x) const
    {
        switch (type()) {
        case Type::ParameterizedFunction:
            return fun().apply(x);
        case Type::GenericFunction:
            return hdr().apply(x);
        case Type::Table:
            return table().apply(x);
        case Type::Uninitialized:
            break;
        }
        return x;
    }
    float applyExtended(float x) const
    {
        switch (type()) {
        case Type::ParameterizedFunction:
            return std::copysign(fun().apply(std::abs(x)), x);
        case Type::GenericFunction:
            return hdr().apply(x);
        case Type::Table:
            return table().apply(x);
        case Type::Uninitialized:
            break;
        }
        return x;
    }
    float applyInverse(float x) const
    {
        switch (type()) {
        case Type::ParameterizedFunction:
            return fun().inverted().apply(x);
        case Type::GenericFunction:
            return hdr().applyInverse(x);
        case Type::Table:
            return table().applyInverse(x);
        case Type::Uninitialized:
            break;
        }
        return x;
    }
    float applyInverseExtended(float x) const
    {
        switch (type()) {
        case Type::ParameterizedFunction:
            return std::copysign(applyInverse(std::abs(x)), x);
        case Type::GenericFunction:
            return hdr().applyInverse(x);
        case Type::Table:
            return table().applyInverse(x);
        case Type::Uninitialized:
            break;
        }
        return x;
    }

    const QColorTransferTable &table() const
    {
        Q_ASSERT(type() == Type::Table);
        return *std::get_if<QColorTransferTable>(&m_data);
    }
    const QColorTransferFunction &fun() const
    {
        Q_ASSERT(type() == Type::ParameterizedFunction);
        return *std::get_if<QColorTransferFunction>(&m_data);
    }
    const QColorTransferGenericFunction &hdr() const
    {
        Q_ASSERT(type() == Type::GenericFunction);
        return *std::get_if<QColorTransferGenericFunction>(&m_data);
    }
    Type type() const noexcept { return Type(m_data.index()); }

    using DataVariant = std::variant<std::monostate, QColorTransferFunction, QColorTransferGenericFunction, QColorTransferTable>;
private:
    DataVariant m_data;

    friend bool comparesEqual(const QColorTrc &lhs, const QColorTrc &rhs)
    {
        return lhs.m_data == rhs.m_data;
    }
    Q_DECLARE_EQUALITY_COMPARABLE_NON_NOEXCEPT(QColorTrc)
};

QT_END_NAMESPACE

#endif // QCOLORTRC
