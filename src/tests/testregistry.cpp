module testregistry;

import std;
import Qt;

namespace testing
{
/**
 * @brief Renders a null pointer value for diagnostic messages.
 *
 * @param value Ignored; any std::nullptr_t produces the same label.
 * @return The literal string "nullptr".
 */
std::string describe (std::nullptr_t value)
{
  static_cast<void> (value);
  return "nullptr";
}

/**
 * @brief Renders a QString for diagnostic messages.
 *
 * @param value The string to render.
 * @return The string's UTF-8 representation; never empty unless the input is.
 */
std::string describe (const QString &value) { return value.toStdString (); }

/**
 * @brief Renders a QVariant for diagnostic messages.
 *
 * @param value The variant to render.
 * @return The variant's string conversion; an invalid variant renders as an
 *         empty string.
 */
std::string describe (const QVariant &value)
{ return value.toString ().toStdString (); }

/**
 * @brief Renders a QColor for diagnostic messages.
 *
 * @param value The color to render.
 * @return The color's name in "#rrggbb" form.
 */
std::string describe (const QColor &value)
{ return value.name ().toStdString (); }

/**
 * @brief Renders a size-vector for diagnostic messages.
 *
 * @param value The elements to render.
 * @return The elements in brace-delimited, comma-separated form, e.g.
 *         "{1, 2, 3}"; an empty vector renders as "{}".
 */
std::string describe (const std::vector<std::size_t> &value)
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

/**
 * @brief Records a failure when the condition is false and reports whether it
 * held.
 *
 * @param condition The condition that must hold.
 * @param description Optional context prepended to the failure message.
 * @param location Source position of the check; captured at the call site by
 *        default.
 * @return true if the condition held (no failure recorded), false otherwise.
 * @post On false, exactly one failure with the composed message is appended to
 *       the collector's failure list; execution continues.
 */
bool FailureCollector::checkTrue (bool condition, std::string_view description,
                                  std::source_location location)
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

/**
 * @brief Fatal variant of checkTrue: unwinds the test when the condition
 * fails.
 *
 * @param condition The condition that must hold.
 * @param description Optional context prepended to the failure message.
 * @param location Source position of the check; captured at the call site by
 *        default.
 * @pre None beyond a usable collector.
 * @post On true, returns normally. On false, the failure is recorded first and
 *       then FatalFailure is thrown, so no caller code runs with a false
 *       precondition.
 */
void FailureCollector::requireTrue (bool condition,
                                    std::string_view description,
                                    std::source_location location)
{
  if (!checkTrue (condition, description, location))
    {
      throw FatalFailure{};
    }
}

/**
 * @brief Records an arbitrary failure message.
 *
 * @param message The diagnostic text to record.
 * @param location Source position of the failure; captured at the call site by
 *        default.
 * @post Exactly one failure with the given message is appended to the
 *       collector's failure list; execution continues.
 */
void FailureCollector::fail (std::string message,
                             std::source_location location)
{ m_failures.push_back (Failure{ std::move (message), location }); }

/**
 * @brief Accessor for all failures recorded so far.
 *
 * @return The failure list in insertion order; the collector must not be
 *         modified while the reference is held.
 */
const std::vector<Failure> &FailureCollector::failures () const noexcept
{ return m_failures; }

/**
 * @brief Queries whether any failure was recorded.
 *
 * @return true if the failure list is non-empty, false otherwise.
 */
bool FailureCollector::failed () const noexcept
{ return !m_failures.empty (); }

/**
 * @brief Returns the process-wide registry singleton.
 *
 * @return The one Registry instance, created on first call; suites register
 *         their tests into it before run().
 */
Registry &Registry::instance ()
{
  static Registry registryInstance;
  return registryInstance;
}

/**
 * @brief Registers a named test function with the registry.
 *
 * @param name The test's unique name, e.g. "suite.check".
 * @param function The test body to invoke with a fresh FailureCollector.
 * @pre No test with the same name is registered yet.
 * @post The test is appended to the run order.
 * @throws std::invalid_argument if the name is already registered.
 */
void Registry::add (std::string_view name, TestFunction function)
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

/**
 * @brief Runs the registry over a raw argv-style argument list.
 *
 * @param argc Number of entries in argv.
 * @param argv The argument vector; null entries are treated as empty strings.
 * @param output Stream the per-test results and summary are written to.
 * @return The exit code of the vector overload: 0 when all selected tests
 *         passed, 1 on failures or no match, 2 on invalid arguments.
 */
int Registry::run (int argc, char **argv, std::ostream &output)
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

/**
 * @brief Extracts the test-name filters from the argument list.
 *
 * Understands "--filter <substring>", "--filter=<substring>", and positional
 * arguments after "--"; Qt options that carry values (e.g. "-platform") are
 * skipped together with their values. The first argument (the program name)
 * is ignored.
 *
 * @param arguments The full argument vector including the program name.
 * @return On success, the filter substrings (possibly empty, meaning "run
 *         everything"). On failure, an unexpected() error message explaining
 *         the offending argument.
 */
std::expected<std::vector<std::string>, std::string>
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

/**
 * @brief Runs the registry over an argument vector.
 *
 * @param arguments The full argument vector including the program name.
 * @param output Stream the per-test results and summary are written to.
 * @return 2 when the arguments are invalid (error message on output),
 * otherwise the result of runTests.
 */
int Registry::run (const std::vector<std::string> &arguments,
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

/**
 * @brief Executes every registered test whose name contains any filter.
 *
 * Empty filters run all tests. Each test runs with a fresh FailureCollector;
 * FatalFailure ends that test early (its diagnostic is already recorded),
 * while exceptions become failures.
 *
 * @param filters The name substrings to match; empty means run everything.
 * @param output Stream the per-test "[PASS]"/"[FAIL]" lines and the summary
 *        are written to.
 * @return 1 when no test matched, 0 when all selected tests passed, 1 when any
 *         failed.
 * @post Every selected test has exactly one result line on output, followed by
 *       a summary line with run/pass/fail counts.
 */
int Registry::runTests (const std::vector<std::string> &filters,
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
#ifdef WORKOUTEDITOR_HAS_STACKTRACE
          // The throwing frames are already unwound when the handler runs,
          // so this trace shows the registry's call path, not the throw
          // site - a safety net for failures whose what() text is generic.
          std::string message{ std::format ("exception: {}",
                                            exception.what ()) };
          try
            {
              const std::stacktrace trace{ std::stacktrace::current () };
              for (const auto &frame : trace)
                {
                  message += std::format ("\n    at {}", frame.description ());
                }
            }
          catch (...)
            {
              message += "\n    (stacktrace unavailable)";
            }
          checks.fail (message);
#else
          checks.fail (std::format ("exception: {}", exception.what ()));
#endif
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
      // Flush per test: when the stream is redirected to a file (CI), it is
      // fully buffered and buffered output is lost if the runner is killed
      // hard (e.g. by a CI timeout), hiding where a hang occurred.
      output.flush ();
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