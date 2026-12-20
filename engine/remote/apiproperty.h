// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef REMOTE_APIPROPERTY_H
#define REMOTE_APIPROPERTY_H

#include <QMetaProperty>
#include <QMetaType>
#include <QTypeRevision>

#include "meta/metabase.h"

// The remote protocol is generated from Qt properties (ARCHITECTURE T15).
// These two helpers keep the meaning the Qt 5 code relied on;
// tests/tst_remoteapi checks them.

namespace remote {

// QMetaProperty::type() is deprecated in Qt 6. This returns what it
// returned: the type id, or QMetaType::User for every user type (Q_ENUM
// enums included). The protocol switches on this value.
inline int propertyTypeId(const QMetaProperty &property)
{
    const int typeId = property.metaType().id();
    return typeId >= QMetaType::User ? static_cast<int>(QMetaType::User) : typeId;
}

// Whether the server publishes changes of this property. Properties marked
// REVISION NO_API_REVISION are left out. Qt 5 returned the revision as
// written (1); Qt 6 returns it encoded as a QTypeRevision with an unknown
// major version (0xFF01), so the old `revision() != NO_API_REVISION` test
// would publish every property.
inline bool isApiProperty(const QMetaProperty &property)
{
    return QTypeRevision::fromEncodedVersion(property.revision()).minorVersion() != NO_API_REVISION;
}

} // namespace remote

#endif // REMOTE_APIPROPERTY_H
