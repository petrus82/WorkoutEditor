export module signal;
import std;

export template <typename... Args>
class Signal
{
    std::vector<std::function<void(Args...)>> m_slots;

public:
    void emitSignal(Args... args)
    {
        for (auto &slot : m_slots)
        {
            slot(args...);
        }
    }

    template <typename Receiver>
    void connect(Receiver *receiver, void (Receiver::*method)(Args...))
    {
        m_slots.emplace_back([receiver, method](Args... args)
        {
            (receiver->*method)(args...);
        });
    }
};
