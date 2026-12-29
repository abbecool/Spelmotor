#include <motor/Window.hpp>

#include <cstdint>

static_assert(static_cast<std::uint16_t>(motor::InputCode::LeftShift) == 11);
static_assert(static_cast<std::uint16_t>(motor::InputCode::Space) == 41);
static_assert(static_cast<std::uint16_t>(motor::InputCode::RightShift) == 42);

int main()
{
    const motor::InputEvent pressed{motor::InputEvent::Type::Press,
                                    motor::InputCode::Space};
    const motor::InputEvent released{motor::InputEvent::Type::Release,
                                     motor::InputCode::RightShift};
    return pressed.type == motor::InputEvent::Type::Press &&
                   released.type == motor::InputEvent::Type::Release
               ? 0
               : 1;
}
