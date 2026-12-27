module library_tests;

import std;
import testregistry;
import signal;
import workoutview;
import interval;

namespace
{
/**
 * @brief Minimal signal receiver used by the wiring tests.
 *
 * Counts how often a signal reaches the receiver and remembers the last
 * received value, so the tests can assert both delivery count and payload.
 */
struct SignalTestReceiver
{
  int calls{ 0 };
  int lastValue{ 0 };

  /** @brief Records a no-argument signal delivery by incrementing @c calls. */
  void handleNoArgs () { ++calls; }

  /** @brief Records a value delivery: increments @c calls and stores
   *  @p value as the last received value. */
  void handleValue (int value)
  {
    ++calls;
    lastValue = value;
  }
};

// Value emitted through Signal<int> by the emitIntArgument test.
constexpr int emittedValue{ 42 };
} // namespace

/**
 * @brief Registers the non-UI regression tests: signal wiring and view
 *        calculations.
 *
 * Adds the "signal.emitNoArguments", "signal.emitIntArgument" and
 * "view.calculateBlockEnds" cases to the global testing registry. They run
 * under the same QApplication as the UI suites but need no window or display.
 *
 * @pre The global testing registry (testing::Registry::instance ()) exists.
 * @post All three tests are registered with the registry and runnable by the
 *       test binary; nothing else is modified.
 */
void registerLibraryTests ()
{
  auto &registry{ testing::Registry::instance () };

  registry.add ("signal.emitNoArguments",
                [] (testing::FailureCollector &checks)
                  {
                    Signal<> signal;
                    SignalTestReceiver receiver;
                    signal.connect (&receiver,
                                    &SignalTestReceiver::handleNoArgs);
                    signal.emitSignal ();
                    checks.checkEq (receiver.calls, 1, "receiver called once");
                  });

  registry.add (
      "signal.emitIntArgument",
      [] (testing::FailureCollector &checks)
        {
          Signal<int> signal;
          SignalTestReceiver receiver;
          signal.connect (&receiver, &SignalTestReceiver::handleValue);
          signal.emitSignal (emittedValue);
          checks.checkEq (receiver.calls, 1, "receiver called once");
          checks.checkEq (receiver.lastValue, emittedValue, "received value");
        });

  registry.add (
      "view.calculateBlockEnds",
      [] (testing::FailureCollector &checks)
        {
          using namespace Workouts;
          struct BlockEndCase
          {
            Repeats repeats;
            std::vector<std::ptrdiff_t> expectedBlocks;
          };
          const std::array<BlockEndCase, 3> cases{
            BlockEndCase{
                Repeats{ Repeat{ .begin = -1, .end = -1, .times = 1 } },
                { 1 },
            },
            BlockEndCase{
                {
                    Repeat{ .begin = 0, .end = 1, .times = 2 },
                },
                { 4 },
            },
            BlockEndCase{
                {
                    Repeat{ .begin = -1, .end = 1, .times = 2 },
                    Repeat{ .begin = 1, .end = 1, .times = 2 },
                },
                { 6, 14 },
            },
          };

          for (const auto &testCase : cases)
            {
              const auto blocks = WorkoutViewTests::testCalculateBlockEnds (
                  testCase.repeats);
              checks.checkEq (blocks.size (), testCase.expectedBlocks.size (),
                              "block count");
              for (std::size_t index{ 0 }; index < blocks.size (); ++index)
                {
                  checks.checkEq (blocks.at (index),
                                  testCase.expectedBlocks.at (index),
                                  std::format ("block {} end", index));
                }
            }
        });
}