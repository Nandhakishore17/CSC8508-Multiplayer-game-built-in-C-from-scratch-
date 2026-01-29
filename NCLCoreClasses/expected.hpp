#pragma once

namespace NCL {
  template <typename Ok, typename Err> class Expected {
  public:
    Expected() = delete;
    Expected(const Ok& ok) : ok(ok), isErr(false) {}
    Expected(const Err& err) : err(err), isErr(true) {}
    Expected(Ok&& ok) : ok(std::move(ok)), isErr(false) {}
    Expected(Err&& err) : err(std::move(err)), isErr(true) {}

    [[nodiscard]] bool has_value() const { return isErr; }

    Ok& value() { return ok; }
    const Ok& value() const { return ok; }
    Err& error() { return err; }
    const Err& error() const { return err; }

    ~Expected() {
      if (isErr) {
        err.~Err();
      } else {
        ok.~Ok();
      }
    }

  private:
    union {
      Ok ok;
      Err err;
    };
    bool isErr;
  };
} // namespace NCL
