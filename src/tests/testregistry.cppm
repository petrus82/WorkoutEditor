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

export inline std::string describe (std::nullptr_t value)
{
  static_cast<void> (value);
  return "nullptr";
}

export inline std::string describe (const QString &value)
{ return value.toStdString (); }

export inline std::string describe (const QVariant &value)
{ return value.toString ().toStdString (); }

export inline std::string describe (const QColor &value)
{ return value.name ().toStdString (); }

export inline std::string describe (const std::vector<std::size_t> &value)
{
  std::ostringstream stream;
  stream << '{';
  bool first{ true };
  for (const auto element : value)
    {
      if (!first)
        {
          stream << ", ";
        }
      first = false;
      stream << element;
    }
  stream << '}';
  return stream.str ();
}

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
    if (actual == expected)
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
                  = std::source_location::current ())
  {
    if (condition)
      {
        return true;
      }
    std::string message
        = description.empty ()
              ? "expected true, got false"
              : std::format ("{}: expected true, got false", description);
    m_failures.push_back (Failure{ std::move (message), location });
    return false;
  }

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
                    = std::source_location::current ())
  {
    if (!checkTrue (condition, description, location))
      {
        throw FatalFailure{};
      }
  }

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
             std::source_location location = std::source_location::current ())
  { m_failures.push_back (Failure{ std::move (message), location }); }

  [[nodiscard]] const std::vector<Failure> &failures () const noexcept
  { return m_failures; }
  [[nodiscard]] bool failed () const noexcept { return !m_failures.empty (); }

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

inline Registry &Registry::instance ()
{
  static Registry registryInstance;
  return registryInstance;
}

inline void Registry::add (std::string_view name, TestFunction function)
{
  const auto duplicate = std::ranges::find_if (
      m_tests, [&name] (const auto &entry) { return entry.first == name; });
  if (duplicate != m_tests.end ())
    {
      throw std::invalid_argument (
          std::format ("duplicate test name '{}'", name));
    }
  m_tests.emplace_back (std::string{ name }, std::move (function));
}

inline int Registry::run (int argc, char **argv, std::ostream &output)
{
  const std::span<char *> arguments{ argv, static_cast<std::size_t> (argc) };
  std::vector<std::string> argumentStrings;
  argumentStrings.reserve (arguments.size ());
  for (const char *argument : arguments)
    {
      argumentStrings.emplace_back (argument == nullptr ? "" : argument);
    }
  return run (argumentStrings, output);
}

inline std::expected<std::vector<std::string>, std::string>
Registry::parseFilters (const std::vector<std::string> &arguments)
{
  std::vector<std::string> filters;
  bool positionalOnly{ false };
  const std::size_t firstArgument{
    arguments.empty () ? std::size_t{ 0 } : std::size_t{ 1 },
  };
  for (std::size_t index{ firstArgument }; index < arguments.size (); ++index)
    {
      const auto &argument{ arguments.at (index) };
      if (positionalOnly)
        {
          filters.push_back (argument);
          continue;
        }
      if (argument == "--")
        {
          positionalOnly = true;
          continue;
        }
      if (argument == "--filter")
        {
          if (index + 1 == arguments.size ())
            {
              return std::unexpected ("--filter requires a value");
            }
          filters.push_back (arguments.at (++index));
          continue;
        }
      if (argument.starts_with ("--filter="))
        {
          filters.push_back (
              argument.substr (std::string_view{ "--filter=" }.size ()));
          continue;
        }

      // QApplication may leave these options in argv. Their values are not
      // test filters and must never be interpreted as positional arguments.
      constexpr std::array<std::string_view, 12> optionsWithValues{
        "-platform",    "-platformpluginpath",
        "-plugin",      "-qwindowgeometry",
        "-qwindowicon", "-display",
        "-geometry",    "-name",
        "-title",       "-style",
        "-stylesheet",  "-session",
      };
      if (std::ranges::find (optionsWithValues, argument)
          != optionsWithValues.end ())
        {
          if (index + 1 < arguments.size ())
            {
              ++index;
            }
          continue;
        }
      if (argument.starts_with ('-'))
        {
          continue;
        }
      return std::unexpected (std::format (
          "unexpected positional argument '{}'; use --filter or --",
          argument));
    }
  return filters;
}

inline int Registry::run (const std::vector<std::string> &arguments,
                          std::ostream &output)
{
  const auto filters{ parseFilters (arguments) };
  if (!filters)
    {
      output << std::format ("error: {}\n", filters.error ());
      return 2;
    }
  return runTests (filters.value (), output);
}

inline int Registry::runTests (const std::vector<std::string> &filters,
                               std::ostream &output) const
{
  int runCount{ 0 };
  int passedCount{ 0 };
  int failedCount{ 0 };
  for (const auto &[testName, testFunction] : m_tests)
    {
      if (!filters.empty ()
          && std::ranges::none_of (filters,
                                   [&testName] (const std::string &filter)
                                     { return testName.contains (filter); }))
        {
          continue;
        }
      ++runCount;
      FailureCollector checks;
      try
        {
          testFunction (checks);
        }
      catch (const FatalFailure &)
        {
          // The requirement already recorded its diagnostic.
        }
      catch (const std::exception &exception)
        {
          checks.fail (std::format ("exception: {}", exception.what ()));
        }
      catch (...)
        {
          checks.fail ("unknown exception");
        }
      if (checks.failed ())
        {
          ++failedCount;
          output << std::format ("[FAIL] {}\n", testName);
          for (const auto &failure : checks.failures ())
            {
              output << std::format (
                  "  {}:{}: {}\n", failure.location.file_name (),
                  failure.location.line (), failure.message);
            }
        }
      else
        {
          ++passedCount;
          output << std::format ("[PASS] {}\n", testName);
        }
    }

  if (runCount == 0)
    {
      output << std::format (
          "No tests match the given filters ({} registered).\n",
          m_tests.size ());
      return 1;
    }
  output << std::format ("{}/{} tests passed, {} failed.\n", passedCount,
                         runCount, failedCount);
  return failedCount == 0 ? 0 : 1;
}
} // namespace testing
