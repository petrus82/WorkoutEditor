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

export inline std::string describe (std::nullptr_t value) { return "nullptr"; }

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

/**
 * @brief Collects every failed check of one test so all failures are
 * reported together (no first-failure-only abort).
 */
export class FailureCollector
{
public:
  template <typename ActualType, typename ExpectedType>
  void checkEq (const ActualType &actual, const ExpectedType &expected,
                std::string_view description = {},
                std::source_location location
                = std::source_location::current ())
  {
    if (!(actual == expected))
      {
        std::string message = std::format (
            "expected {}, got {}", describe (expected), describe (actual));
        if (!description.empty ())
          {
            message = std::format ("{}: {}", description, message);
          }
        m_failures.push_back (Failure{ message, location });
      }
  }

  void checkTrue (bool condition, std::string_view description = {},
                  std::source_location location
                  = std::source_location::current ())
  {
    if (!condition)
      {
        std::string message
            = description.empty ()
                  ? "expected true, got false"
                  : std::format ("{}: expected true, got false", description);
        m_failures.push_back (Failure{ message, location });
      }
  }

  void fail (std::string message,
             std::source_location location = std::source_location::current ())
  { m_failures.push_back (Failure{ std::move (message), location }); }

  [[nodiscard]] auto failures () const { return m_failures; }
  [[nodiscard]] bool failed () const { return !m_failures.empty (); }

private:
  std::vector<Failure> m_failures;
};

export using TestFunction = std::function<void (FailureCollector &)>;

/**
 * @brief Registry of named test functions. Positional argv entries are
 * substring filters on the test names; arguments starting with '-' are
 * ignored (Qt may leave them in argv after QApplication parsed them).
 */
export class Registry
{
public:
  static Registry &instance ();
  void add (std::string_view name, TestFunction function);
  int run (int argc, char **argv);

private:
  std::vector<std::pair<std::string, TestFunction>> m_tests;
};

inline Registry &Registry::instance ()
{
  static Registry registryInstance;
  return registryInstance;
}

inline void Registry::add (std::string_view name, TestFunction function)
{ m_tests.emplace_back (std::string{ name }, std::move (function)); }

inline int Registry::run (int argc, char **argv)
{
  std::vector<std::string> filters;
  const std::span<char *> arguments{ argv, static_cast<std::size_t> (argc) };
  for (const char *argument : arguments | std::views::drop (1))
    {
      if (argument != nullptr && *argument != '-')
        {
          filters.emplace_back (argument);
        }
    }

  int runCount = 0;
  int passedCount = 0;
  int failedCount = 0;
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
          std::println ("[FAIL] {}", testName);
          for (const auto &failure : checks.failures ())
            {
              std::println ("  {}:{}: {}", failure.location.file_name (),
                            failure.location.line (), failure.message);
            }
        }
      else
        {
          ++passedCount;
          std::println ("[PASS] {}", testName);
        }
    }

  if (runCount == 0)
    {
      std::println ("No tests match the given filters ({} registered).",
                    m_tests.size ());
      return 1;
    }
  std::println ("{}/{} tests passed, {} failed.", passedCount, runCount,
                failedCount);
  return failedCount == 0 ? 0 : 1;
}
}