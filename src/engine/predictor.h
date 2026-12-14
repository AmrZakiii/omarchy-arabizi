#pragma once
#include <chrono>
#include <string>
#include <string_view>

namespace laren::engine {
// A single synchronous request with a strict deadline. Late replies are drained
// before sending another request, never reused across words or input contexts.
class Predictor {
  public:
    Predictor() = default;
    Predictor(const Predictor&) = delete;
    Predictor& operator=(const Predictor&) = delete;
    ~Predictor();
    void warm();
    std::u32string predict(std::string_view latin);

  private:
    using Clock = std::chrono::steady_clock;
    void stop();
    bool ready();
    bool pending_ = false;
    int fd_ = -1;
    Clock::time_point nextStart_{}, sent_{};
};
} // namespace laren::engine
