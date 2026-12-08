// Standalone acceptance test. This does not identify actors in AC2.
#include <array>
#include <cassert>
#include <iostream>
enum class Role { Unknown, Doctor, Tailor, Merchant, Civilian, Guard, OtherNonVendor };
enum class Interaction { Trade, Talk, Contact, Push, Grab, Displace, Attack };
constexpr bool allow(Role role, Interaction action) {
    // Let AC2 decide whether a conversation or transaction is available.
    if (action == Interaction::Trade || action == Interaction::Talk) return true;
    switch (role) {
        case Role::Civilian:
        case Role::Guard:
        case Role::OtherNonVendor: return true;
        default: return false;
    }
}
int main() {
    constexpr std::array roles{Role::Unknown, Role::Doctor, Role::Tailor, Role::Merchant,
                               Role::Civilian, Role::Guard, Role::OtherNonVendor};
    for (auto r : roles) {
        assert(allow(r, Interaction::Talk) && allow(r, Interaction::Trade));
        for (auto a : {Interaction::Contact, Interaction::Push, Interaction::Grab,
                       Interaction::Displace, Interaction::Attack}) {
            const bool expected = r == Role::Civilian || r == Role::Guard || r == Role::OtherNonVendor;
            assert(allow(r, a) == expected);
        }
    }
    std::cout << "PASS: 7 roles, 7 interactions. Offline policy only.\n";
}
