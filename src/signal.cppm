export module signal;
import std;

// Receivers are deliberately raw, non-owning pointers. A receiver must
// outlive the signal and must not be destroyed before a later emission;
// connection tokens/QObject-aware disconnection would be required to relax
// that precondition.
export template <typename... Args> class Signal
{
  std::vector<std::function<void (Args...)>> m_slots;

public:
  void emitSignal (Args... args)
  {
    for (auto &slot : m_slots)
      {
        slot (args...);
      }
  }

  template <typename Receiver>
  void connect (Receiver *receiver, void (Receiver::*method) (Args...))
  {
    m_slots.emplace_back ([receiver, method] (Args... args)
                            { (receiver->*method) (args...); });
  }
};
