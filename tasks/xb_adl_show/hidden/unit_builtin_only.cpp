#include "show_builtin.hpp"

std::string builtin_only_line() {
    std::string out;
    show::append(out, "lit");
    show::append(out, ' ');
    show::append(out, 7L);
    show::append(out, ' ');
    show::append(out, static_cast<unsigned short>(9));
    show::append(out, ' ');
    show::append(out, true);
    show::append(out, ' ');
    show::append(out, 0.25f);
    return out;
}
