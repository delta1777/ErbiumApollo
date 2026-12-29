#pragma once
#include <string_view>

// How a reflected field stores one object. The type is taken from the name of its field class, never from its size: a
// weak reference is as big as a pointer (reading 23.20's PlayerTeamPrivate as a pointer crashed the server in R146).
enum class ObjectRefKind { Unknown, Pointer, Weak };
inline ObjectRefKind ObjectRefKindOf(std::string_view FieldClass)
{
    if (FieldClass == "ObjectProperty" || FieldClass == "ObjectPtrProperty") return ObjectRefKind::Pointer;
    if (FieldClass == "WeakObjectProperty") return ObjectRefKind::Weak;
    return ObjectRefKind::Unknown;
}
