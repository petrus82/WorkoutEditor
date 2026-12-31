module;

// clang-format off
// On libstdc++, keep <bits/stdc++.h> before the Qt includes: Qt's
// qobjectdefs.h defines the (empty) `emit` macro, which would mangle
// std::syncbuf::emit() in <syncstream>. The MSVC STL has no such header;
// there `import std` supplies the standard library, and no textual header
// parsed after the Qt includes contains syncbuf::emit, so the mangling
// cannot occur.
#if __has_include(<bits/stdc++.h>)
#include <bits/stdc++.h>
#endif
#include <QtCore>
#include <QtGui>
#include <QtWidgets>
// clang-format on

export module Qt;
import std;

export {
// Vendored, generated content: the Qt export list produced by the
// qt-export-generator tool of the sibling QtAdapter project (regenerate it
// there and copy the result over when Qt is upgraded). Do not edit by hand.
#include "../QtAdapter/generated_qt_exports.inc"

#undef QStringLiteral
  // Not exactly the same, but it does what it should do
  auto constexpr QStringLiteral (std::string_view literal)
  { return QLatin1StringView (literal.data (), std::ssize (literal)); }
}; // export