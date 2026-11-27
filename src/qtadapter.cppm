module;

#include <bits/stdc++.h>
#include <QtCore>
#include <QtGui>
#include <QtWidgets>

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