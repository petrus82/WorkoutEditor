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
        Repeats{ Repeat{ .begin = 0, .end = 1, .times = 2 } },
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
      const auto blocks
          = WorkoutViewTests::testCalculateBlockEnds (testCase.repeats);
      EXPECT_EQ (blocks, testCase.expectedBlocks);
    }
}

int main (int argc, char **argv)
{
  ::testing::InitGoogleTest (&argc, argv);
  return RUN_ALL_TESTS ();
}