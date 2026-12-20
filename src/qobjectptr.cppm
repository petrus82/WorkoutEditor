export module qobjectptr;

import std;
import Qt;

// Single choke point for raw `new` of QObject subclasses. Qt's parent-child
// ownership model deletes every allocated object with its parent, so smart
// pointers would double-free. Centralizing the allocation here keeps the one
// justified cppcoreguidelines-owning-memory suppression in a single place.
export template <class QObjectType, class... Args>
    requires std::is_base_of_v<QObject, QObjectType>
QObjectType *getQtObjectPtr (Args &&...args)
{
  // Qt parent or layout owns the object; no smart pointer is needed.
  // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
  return new QObjectType (std::forward<Args> (args)...);
}
