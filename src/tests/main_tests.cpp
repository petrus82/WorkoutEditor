#include <gtest/gtest.h>

import std;
import signal;
import workoutview;
import workoutlib;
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
}

TEST (SignalTests, EmitNoArguments)
{
  Signal<> signal;
  SignalTestReceiver receiver;
  signal.connect (&receiver, &SignalTestReceiver::handleNoArgs);
  signal.emitSignal ();
  EXPECT_EQ (receiver.calls, 1);
}

TEST (SignalTests, EmitIntArgument)
{
  constexpr int emittedValue{ 42 };
  Signal<int> signal;
  SignalTestReceiver receiver;
  signal.connect (&receiver, &SignalTestReceiver::handleValue);
  signal.emitSignal (emittedValue);
  EXPECT_EQ (receiver.calls, 1);
  EXPECT_EQ (receiver.lastValue, emittedValue);
}

TEST (WorkoutViewTests, CalculateBlockEnds)
{
  using namespace Workouts;
  Repeats repeats{ Repeat{ .begin = -1, .end = -1, .times = 1 } };

  auto blocks = WorkoutViewTests::testCalculateBlockEnds (repeats);

  ASSERT_EQ (blocks.size (), 1)
      << "Size check failed for Repeats with Parent Interval";
  EXPECT_EQ (blocks.at (0), 1) << "Expected 1 block for Repeats with one repeat";

  repeats = { Repeat{ .begin = 0, .end = 1, .times = 2 } };
  blocks = WorkoutViewTests::testCalculateBlockEnds (repeats);
  ASSERT_EQ (blocks.size (), 1)
      << "Expected 1 block for Repeat with times = 2";
  EXPECT_EQ (blocks.at (0), 4) << "Expected 4 for block end";
  repeats = { Repeat{ .begin = -1, .end = 1, .times = 2 },
              Repeat{ .begin = 1, .end = 1, .times = 2 }, };
  blocks = WorkoutViewTests::testCalculateBlockEnds (repeats);
  ASSERT_EQ (blocks.size (), 2)
      << "Expected 2 block ends for 2 nested Repeats";
  EXPECT_EQ (blocks.at (0), 6) << "Expected 3 for nested block end 1";
  EXPECT_EQ (blocks.at (1), 14) << "Expected 4 for nested block end 2";
}

int main (int argc, char **argv)
{
  ::testing::InitGoogleTest (&argc, argv);
  return RUN_ALL_TESTS ();
}