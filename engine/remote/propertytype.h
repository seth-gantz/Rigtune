// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef REMOTE_PROPERTYTYPE_H
#define REMOTE_PROPERTYTYPE_H

#include <QMetaProperty>
#include <QMetaType>

namespace remote {

// QMetaProperty::type() is deprecated in Qt 6. This returns what it
// returned: the type id, or QMetaType::User for every user type (Q_ENUM
// enums included). The remote protocol switches on this value.
inline int propertyTypeId(const QMetaProperty &property)
{
    const int typeId = property.metaType().id();
    return typeId >= QMetaType::User ? static_cast<int>(QMetaType::User) : typeId;
}

} // namespace remote

#endif // REMOTE_PROPERTYTYPE_H
