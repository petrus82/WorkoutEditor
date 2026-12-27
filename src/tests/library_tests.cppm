export module library_tests;

import std;
import testregistry;
import signal;
import workoutview;
import interval;

namespace
{
struct SignalTestReceiver
{
  int calls{ 0 };
  int lastValue{ 0 };
  void handleNoArgs () { ++calls; }
  void handleValue (int value)
  {
    ++calls;
    lastValue = value;
  }
};

constexpr int emittedValue{ 42 };
} // namespace

/** Registers the non-UI regression tests: signal wiring and view
 *  calculations. They run under the same QApplication as the UI suites but
 *  need no window or display. */
export void registerLibraryTests ()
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