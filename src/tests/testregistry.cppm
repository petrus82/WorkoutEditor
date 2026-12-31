export module testregistry;

import std;
import Qt;

namespace testing
{
export template <typename T>
concept Streamable
    = requires (std::ostream &stream, const T &value) { stream << value; };

export template <typename T>
concept Formattable = requires (const T &value) {
  { std::format ("{}", value) } -> std::convertible_to<std::string>;
};

// Value-description overloads for checkEq diagnostics. The non-template
// overloads below are preferred over the describe<T> template for their
// argument types. Defined in the module implementation unit.
export std::string describe (std::nullptr_t value);
export std::string describe (const QString &value);
export std::string describe (const QVariant &value);
export std::string describe (const QColor &value);
export std::string describe (const std::vector<std::size_t> &value);

export template <typename T> std::string describe (const T &value)
{
  if constexpr (std::is_same_v<T, bool>)
    {
      return value ? "true" : "false";
    }
  else if constexpr (std::is_enum_v<T>)
    {
      return std::format ("{}", std::to_underlying (value));
    }
  else if constexpr (Streamable<T>)
    {
      std::ostringstream stream;
      stream << value;
      return stream.str ();
    }
  else if constexpr (Formattable<T>)
    {
      return std::format ("{}", value);
    }
  else
    {
      return "<unprintable>";
    }
}

export struct Failure
{
  std::string message;
  std::source_location location;
};

// Internal control flow for a failed requirement. The failure has already
// been recorded in the collector when this exception is thrown. Exported so
// same-translation-unit test helpers can reuse it: the clang analyzer does
// not inline the registry's module-boundary checks, but it does inline
// helpers defined next to the test that sees the throw.
export class FatalFailure final
{
};

/**
 * @brief Collects failed checks and provides nonfatal and fatal variants.
 *
 * Nonfatal checks continue so independent failures are reported together.
 * Fatal requirements record their failure and unwind the current test before
 * a caller can dereference an invalid pointer, index, or expected value.
 */
export class FailureCollector
{
public:
  template <typename ActualType, typename ExpectedType>
  bool checkEq (const ActualType &actual, const ExpectedType &expected,
                std::string_view description = {},
                std::source_location location
                = std::source_location::current ())
  {
    bool equal;
    if constexpr (std::is_integral_v<ActualType>
                  && std::is_integral_v<ExpectedType>)
      {
        // Mixed-signedness integers (e.g. a size against an int literal) are
        // well-defined for equality but trip -Wsign-compare; cmp_equal
        // performs the comparison without the warning.
        equal = std::cmp_equal (actual, expected);
      }
    else
      {
        equal = actual == expected;
      }
    if (equal)
      {
        return true;
      }
    std::string message = std::format ("expected {}, got {}",
                                       describe (expected), describe (actual));
    if (!description.empty ())
      {
        message = std::format ("{}: {}", description, message);
      }
    m_failures.push_back (Failure{ std::move (message), location });
    return false;
  }

  bool checkTrue (bool condition, std::string_view description = {},
                  std::source_location location
                  = std::source_location::current ());

  template <typename ActualType, typename ExpectedType>
  void requireEq (const ActualType &actual, const ExpectedType &expected,
                  std::string_view description = {},
                  std::source_location location
                  = std::source_location::current ())
  {
    if (!checkEq (actual, expected, description, location))
      {
        throw FatalFailure{};
      }
  }

  void requireTrue (bool condition, std::string_view description = {},
                    std::source_location location
                    = std::source_location::current ());

  template <typename T>
  T *requireNotNull (T *pointer, std::string_view description = {},
                     std::source_location location
                     = std::source_location::current ())
  {
    if (checkTrue (pointer != nullptr, description, location))
      {
        return pointer;
      }
    throw FatalFailure{};
  }

  template <typename T, typename E>
  T &requireValue (std::expected<T, E> &expected,
                   std::string_view description = {},
                   std::source_location location
                   = std::source_location::current ())
  {
    if (checkTrue (expected.has_value (), description, location))
      {
        return expected.value ();
      }
    throw FatalFailure{};
  }

  template <typename T, typename E>
  const T &requireValue (const std::expected<T, E> &expected,
                         std::string_view description = {},
                         std::source_location location
                         = std::source_location::current ())
  {
    if (checkTrue (expected.has_value (), description, location))
      {
        return expected.value ();
      }
    throw FatalFailure{};
  }

  void fail (std::string message,
             std::source_location location = std::source_location::current ());

  [[nodiscard]] const std::vector<Failure> &failures () const noexcept;
  [[nodiscard]] bool failed () const noexcept;

private:
  std::vector<Failure> m_failures;
};

export using TestFunction = std::function<void (FailureCollector &)>;

/**
 * @brief Explicit registry of named test functions.
 *
 * Filters are supplied with --filter <substring>, --filter=<substring>, or
 * as positional arguments after --. Qt options and their values are skipped;
 * other positional arguments before -- are rejected rather than guessed at.
 */
export class Registry
{
public:
  static Registry &instance ();
  void add (std::string_view name, TestFunction function);
  int run (int argc, char **argv, std::ostream &output = std::cout);
  int run (const std::vector<std::string> &arguments,
           std::ostream &output = std::cout);

private:
  static std::expected<std::vector<std::string>, std::string>
  parseFilters (const std::vector<std::string> &arguments);
  int runTests (const std::vector<std::string> &filters,
                std::ostream &output) const;

  std::vector<std::pair<std::string, TestFunction>> m_tests;
};

} // namespace testing