export module workoutcommon;
import std;

export enum class NodeType : std::uint8_t
{
  WorkoutType,
  IntervalType,
  RepeatType,
};

// Whole-workout intensity basis. Power workouts express intensity in watts,
// %FTP or power zones; heart-rate workouts in bpm, %max HR or HR zones.
export enum class IntensityBasis : std::uint8_t
{
  Power,
  HeartRate,
};