module runner_tests;

import std;
import testregistry;

namespace
{
/**
 * @brief Registers a test that always passes without recording failures.
 *
 * @param registry The registry the passing test is added to.
 * @param name The name the passing test is registered under.
 * @pre @p registry must not already contain a test named @p name.
 * @post @p registry contains a test named @p name whose body records no
 *       failures, so running it always succeeds.
 */
void addPassingTest (testing::Registry &registry, std::string_view name)
{
  registry.add (name, [] (testing::FailureCollector &) {});
}

/**
 * @brief Runs a registry with command-line arguments and captures its output.
 *
 * @param registry The registry whose tests are run.
 * @param arguments The command-line arguments the run is invoked with.
 * @param output Receives the runner's captured textual output.
 * @return The runner's exit status for the run.
 */
int runWithOutput (testing::Registry &registry,
                   const std::vector<std::string> &arguments,
                   std::string &output)
{
  std::ostringstream stream;
  const int status{ registry.run (arguments, stream) };
  output = stream.str ();
  return status;
}
} // namespace

/**
 * @brief Registers focused tests for the custom runner itself.
 *
 * Registers the "runner.failureReporting", "runner.fatalRequirements" and
 * "runner.registrationAndFilters" tests, which exercise failure reporting,
 * fatal-requirement handling, and test registration and filtering of the
 * custom testing runner.
 * @post The global testing registry contains the three registered tests.
 */
void registerRunnerTests ()
{
  auto &registry{ testing::Registry::instance () };

  registry.add (
      "runner.failureReporting",
      [] (testing::FailureCollector &checks)
        {
          testing::Registry localRegistry;
          addPassingTest (localRegistry, "passing");
          localRegistry.add ("failing",
                             [] (testing::FailureCollector &failures)
                               {
                                 failures.checkEq (1, 2, "first failure");
                                 failures.checkTrue (false, "second failure");
                               });
          localRegistry.add ("throwing", [] (testing::FailureCollector &)
                               { throw std::runtime_error ("boom"); });

          std::string output;
          const int status{
            runWithOutput (localRegistry, { "Tests" }, output),
          };
          checks.checkEq (status, 1, "failing tests produce a nonzero status");
          checks.checkTrue (output.contains ("[PASS] passing"),
                            "passing test is reported");
          checks.checkTrue (output.contains ("first failure"),
                            "first nonfatal failure is reported");
          checks.checkTrue (output.contains ("second failure"),
                            "multiple nonfatal failures are reported");
          checks.checkTrue (output.contains ("exception: boom"),
                            "exceptions become test failures");
          checks.checkTrue (output.contains ("runner_tests.cpp:"),
                            "failure diagnostics include source locations");
          checks.checkTrue (output.contains ("1/3 tests passed, 2 failed."),
                            "summary contains complete run counts");
        });

  registry.add (
      "runner.fatalRequirements",
      [] (testing::FailureCollector &checks)
        {
          testing::Registry localRegistry;
          localRegistry.add (
              "fatalTrue",
              [] (testing::FailureCollector &failures)
                {
                  failures.requireTrue (false, "required condition");
                  failures.checkTrue (false, "fatal true continued");
                });
          localRegistry.add (
              "fatalEquality",
              [] (testing::FailureCollector &failures)
                {
                  failures.requireEq (1, 2, "required equality");
                  failures.checkTrue (false, "fatal equality continued");
                });
          localRegistry.add (
              "fatalPointer",
              [] (testing::FailureCollector &failures)
                {
                  int *pointer{ nullptr };
                  failures.requireNotNull (pointer, "required pointer");
                  failures.checkTrue (false, "fatal pointer continued");
                });
          localRegistry.add (
              "fatalExpected",
              [] (testing::FailureCollector &failures)
                {
                  std::expected<int, std::string> empty{ std::unexpected (
                      std::string{ "missing" }) };
                  failures.requireValue (empty, "required value");
                  failures.checkTrue (false, "fatal expected continued");
                });
          localRegistry.add ("nonfatal",
                             [] (testing::FailureCollector &failures)
                               {
                                 failures.checkTrue (false, "nonfatal first");
                                 failures.checkTrue (false, "nonfatal second");
                               });

          std::string output;
          const int status{
            runWithOutput (localRegistry, { "Tests" }, output),
          };
          checks.checkEq (status, 1,
                          "fatal failures produce a nonzero status");
          checks.checkTrue (output.contains ("required condition"),
                            "fatal true diagnostic is reported");
          checks.checkTrue (output.contains ("required equality"),
                            "fatal equality diagnostic is reported");
          checks.checkTrue (output.contains ("required pointer"),
                            "fatal pointer diagnostic is reported");
          checks.checkTrue (output.contains ("required value"),
                            "fatal expected diagnostic is reported");
          checks.checkTrue (output.contains ("nonfatal first")
                                && output.contains ("nonfatal second"),
                            "nonfatal checks still collect multiple failures");
          checks.checkTrue (
              !output.contains ("fatal true continued")
                  && !output.contains ("fatal equality continued")
                  && !output.contains ("fatal pointer continued")
                  && !output.contains ("fatal expected continued"),
              "fatal requirements stop only the current test");
        });

  registry.add (
      "runner.registrationAndFilters",
      [] (testing::FailureCollector &checks)
        {
          testing::Registry localRegistry;
          addPassingTest (localRegistry, "alpha");
          addPassingTest (localRegistry, "beta");

          bool duplicateRejected{ false };
          try
            {
              addPassingTest (localRegistry, "alpha");
            }
          catch (const std::invalid_argument &error)
            {
              duplicateRejected = std::string_view{ error.what () }.contains (
                  "duplicate test name");
            }
          checks.checkTrue (duplicateRejected,
                            "duplicate registration is rejected");

          std::string output;
          int status{
            runWithOutput (
                localRegistry,
                { "Tests", "-platform", "alpha", "--filter", "beta" }, output),
          };
          checks.checkEq (status, 0, "explicit filter run succeeds");
          checks.checkTrue (output.contains ("[PASS] beta"),
                            "requested filter runs its test");
          checks.checkTrue (!output.contains ("[PASS] alpha"),
                            "Qt option values are not test filters");

          status = runWithOutput (localRegistry, { "Tests", "--filter=alpha" },
                                  output);
          checks.checkEq (status, 0, "equals-form filter succeeds");
          checks.checkTrue (output.contains ("[PASS] alpha")
                                && !output.contains ("[PASS] beta"),
                            "equals-form filter selects one test");

          status = runWithOutput (localRegistry, { "Tests", "--", "alpha" },
                                  output);
          checks.checkEq (status, 0, "positional separator filter succeeds");
          checks.checkTrue (
              output.contains ("[PASS] alpha")
                  && !output.contains ("[PASS] beta"),
              "positional arguments after separator are filters");

          status = runWithOutput (
              localRegistry, { "Tests", "--filter", "-platform" }, output);
          checks.checkEq (status, 1, "option-like filter value is accepted");
          checks.checkTrue (output.contains ("No tests match"),
                            "option-like filter value is not reparsed");

          status = runWithOutput (localRegistry,
                                  { "Tests", "--filter", "missing" }, output);
          checks.checkEq (status, 1, "no matching tests fails");
          checks.checkTrue (output.contains ("No tests match"),
                            "no-match diagnostic is reported");

          status = runWithOutput (localRegistry, { "Tests", "alpha" }, output);
          checks.checkEq (status, 2,
                          "ambiguous positional argument is rejected");
          checks.checkTrue (output.contains ("unexpected positional argument"),
                            "positional argument diagnostic is reported");
        });
}
