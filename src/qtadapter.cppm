module;

// clang-format off
// Keep <bits/stdc++.h> before the Qt includes: Qt's qobjectdefs.h defines the
// (empty) `emit` macro, which would mangle std::syncbuf::emit() in <syncstream>.
#include <bits/stdc++.h>
#include <QtCore>
#include <QtGui>
#include <QtWidgets>
// clang-format on

export module Qt;
import std;

export {
    #include "../../QtAdapter/generated_qt_exports.inc"

    #undef QStringLiteral
    // Not exactly the same, but it does what it should do
    auto constexpr QStringLiteral(std::string_view literal)
    {
        return QLatin1StringView(literal.data(), std::ssize(literal));
    }
}; // export