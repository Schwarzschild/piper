// Standalone SDL3 joystick diagnostic for Piper. Run with tools/test-joystick.sh.
#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <memory>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include <sys/select.h>
#include <unistd.h>

namespace {
struct Range {
    int low = SDL_JOYSTICK_AXIS_MAX;
    int high = SDL_JOYSTICK_AXIS_MIN;
    void add(int value) {
        low = std::min(low, value);
        high = std::max(high, value);
    }
};

struct Axis {
    int value = 0;
    Range travel;
    Range idle;
    long long sum = 0;
    int samples = 0;

    int center() const { return samples ? static_cast<int>(sum / samples) : 0; }
};

const std::array<std::string, 7> controls = {
    "Stick RIGHT (roll)", "Stick FORWARD (pitch)", "Trigger (both brakes)",
    "Lower left (throttle down)", "Lower right (throttle up)",
    "Upper left", "Upper right"
};

SDL_JoystickID selectDevice() {
    int count = 0;
    std::unique_ptr<SDL_JoystickID, decltype(&SDL_free)> ids(
        SDL_GetJoysticks(&count), SDL_free);
    if (!ids) throw std::runtime_error(SDL_GetError());
    if (!count) throw std::runtime_error(
        "No joystick detected. Connect the ST90 and run again.\n"
        "On the Mac, check System Information > USB for the device.");

    for (int i = 0; i < count; ++i) {
        const char* name = SDL_GetJoystickNameForID(ids.get()[i]);
        std::cout << i + 1 << ". " << (name ? name : "Unnamed joystick") << '\n';
    }
    if (count == 1) return ids.get()[0];

    std::string line;
    while (std::cout << "Choose a device number: " && std::getline(std::cin, line)) {
        std::istringstream input(line);
        int choice;
        if (input >> choice && choice >= 1 && choice <= count)
            return ids.get()[choice - 1];
    }
    throw std::runtime_error("No device selected.");
}

// Keep normal line editing and Ctrl-C while polling SDL on the main thread.
std::optional<std::string> readCommand() {
    fd_set inputs;
    FD_ZERO(&inputs);
    FD_SET(STDIN_FILENO, &inputs);
    timeval timeout{};
    int n = select(STDIN_FILENO + 1, &inputs, nullptr, nullptr, &timeout);
    if (n < 0 && errno != EINTR) throw std::runtime_error(std::strerror(errno));
    if (n <= 0) return std::nullopt;
    std::string line;
    if (!std::getline(std::cin, line)) return "q";
    return line;
}

void saveReport(const std::string& report) {
    std::cout << '\n' << report << std::flush;
    char path[] = "piper-joystick-XXXXXX.txt";
    int fd = mkstemps(path, 4);
    FILE* file = fd < 0 ? nullptr : fdopen(fd, "w");
    if (!file) {
        if (fd >= 0) close(fd);
        throw std::runtime_error("Could not create report. Copy the results above.");
    }
    bool ok = std::fputs(report.c_str(), file) >= 0;
    if (std::fclose(file) != 0 || !ok)
        throw std::runtime_error("Report write failed. Copy the results above.");
    std::cout << "Saved " << path << " in the current directory.\n";
}

void inspect(SDL_Joystick* stick) {
    const int na = SDL_GetNumJoystickAxes(stick);
    const int nb = SDL_GetNumJoystickButtons(stick);
    const int nh = SDL_GetNumJoystickHats(stick);
    if (na < 0 || nb < 0 || nh < 0) throw std::runtime_error(SDL_GetError());

    const char* name = SDL_GetJoystickName(stick);
    std::ostringstream header;
    header << "PIPER  /  " << (name ? name : "Unnamed joystick")
           << "\n" << na << " axes, " << nb << " buttons, " << nh
           << " hats   |   SDL indices start at 0\n";
    const auto id = SDL_GetJoystickID(stick);
    std::vector<Axis> axes(na);
    std::vector<int> presses(nb);
    std::vector<int> held;
    std::array<int, controls.size()> mapping;
    mapping.fill(-1);
    std::array<int, 2> direction{};
    enum class Phase { ready, measuring, assign, monitor };
    Phase phase = Phase::ready;
    size_t step = 0;
    Uint64 endIdle = 0, redraw = 0;
    std::string message;
    bool disconnected = false;
    const bool live = isatty(STDOUT_FILENO);
    if (!live) std::cout << header.str();

    auto capture = [&]() -> std::string {
        if (step < 2) {
            int best = -1, largest = 0, second = 0;
            for (int i = 0; i < na; ++i) {
                int delta = std::abs(axes[i].value - axes[i].center());
                if (delta > largest) {
                    second = largest;
                    largest = delta;
                    best = i;
                } else {
                    second = std::max(second, delta);
                }
            }
            if (largest < 8000 || second * 2 >= largest)
                return "Move fully in just that direction and hold while pressing Return.";
            if (step == 1 && best == mapping[0])
                return "That axis was already used for roll. Try again or skip.";
            mapping[step] = best;
            direction[step] = axes[best].value > axes[best].center() ? 1 : -1;
        } else {
            if (held.size() != 1) return "Hold exactly one button and press Return.";
            if (std::find(mapping.begin() + 2, mapping.end(), held[0]) != mapping.end())
                return "That button was already assigned. Try again or skip.";
            mapping[step] = held[0];
        }
        return {};
    };

    auto results = [&]() {
        std::ostringstream out;
        for (size_t i = 0; i < controls.size(); ++i) {
            out << std::left << std::setw(29) << controls[i];
            if (mapping[i] < 0) out << "unmapped";
            else if (i < 2) out << "axis " << mapping[i]
                                << (direction[i] > 0 ? " increases" : " decreases");
            else out << "button " << mapping[i];
            out << '\n';
        }
        return out.str();
    };

    while (true) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) return;
            if (event.type == SDL_EVENT_JOYSTICK_BUTTON_DOWN &&
                event.jbutton.which == id && event.jbutton.button < nb)
                ++presses[event.jbutton.button];
        }
        if (!SDL_JoystickConnected(stick)) {
            disconnected = true;
            break;
        }
        const Uint64 now = SDL_GetTicks();
        for (int i = 0; i < na; ++i) {
            Axis& a = axes[i];
            a.value = SDL_GetJoystickAxis(stick, i);
            a.travel.add(a.value);
            if (phase == Phase::measuring) {
                a.idle.add(a.value);
                a.sum += a.value;
                ++a.samples;
            }
        }
        held.clear();
        for (int i = 0; i < nb; ++i)
            if (SDL_GetJoystickButton(stick, i)) held.push_back(i);

        if (phase == Phase::measuring && now >= endIdle) {
            phase = Phase::assign;
            redraw = 0;
        }
        if (now >= redraw) {
            std::ostringstream out;
            if (live) {
                out << "\033[H\033[J" << header.str()
                    << "\nAxis     Now     Min     Max   Center   Idle span (peak-to-peak)\n";
                for (int i = 0; i < na; ++i) {
                    const Axis& a = axes[i];
                    out << std::setw(4) << i << std::setw(8) << a.value
                        << std::setw(8) << a.travel.low << std::setw(8) << a.travel.high;
                    if (a.samples) out << std::setw(9) << a.center()
                                       << std::setw(9) << a.idle.high - a.idle.low;
                    out << '\n';
                }
                out << "\nHeld buttons: " << (held.empty() ? "none" : "");
                for (int b : held) out << b << ' ';
                for (int i = 0; i < nh; ++i)
                    out << "   Hat " << i << " = " << int(SDL_GetJoystickHat(stick, i));
                out << "\nPress counts:";
                for (int i = 0; i < nb; ++i) out << "  B" << i << '=' << presses[i];
                out << "\n\n";
            }
            switch (phase) {
            case Phase::ready:
                out << "Move the stick around once, then release it.\n"
                    << "Press Return to measure the resting position for two seconds.\n";
                break;
            case Phase::measuring:
                out << "Measuring center and jitter. Leave the stick still...\n";
                break;
            case Phase::assign:
                out << step + 1 << "/" << controls.size() << "  Hold "
                    << controls[step] << " and press Return.\n"
                    << "Type s and press Return to skip this control.\n";
                break;
            case Phase::monitor:
                out << results() << "\nMove all axes through their full range. Try every button.\n"
                    << "Press Return to finish and save the report.\n";
                break;
            }
            out << "r + Return restarts    q + Return saves and exits\n" << message;
            std::cout << out.str() << '\n' << std::flush;
            redraw = live ? now + 70 : SDL_MAX_UINT64;
        }

        if (auto cmd = readCommand()) {
            redraw = 0;
            message.clear();
            if (*cmd == "q") break;
            if (*cmd == "r") {
                axes.assign(na, Axis{});
                mapping.fill(-1);
                std::fill(presses.begin(), presses.end(), 0);
                phase = Phase::ready;
                step = 0;
            } else if (phase == Phase::ready && cmd->empty()) {
                endIdle = now + 2000;
                phase = Phase::measuring;
            } else if (phase == Phase::assign && (cmd->empty() || *cmd == "s")) {
                if (cmd->empty()) message = capture();
                if (message.empty() && ++step == controls.size()) phase = Phase::monitor;
            } else if (phase == Phase::monitor && cmd->empty()) {
                break;
            }
        }
        SDL_Delay(8);
    }

    std::ostringstream report;
    report << header.str();
    if (disconnected) report << "Disconnected during test. Partial results.\n";
    report << '\n' << results() << '\n';
    for (int i = 0; i < na; ++i) {
        const Axis& a = axes[i];
        report << "Axis " << i;
        if (a.travel.low <= a.travel.high)
            report << "  range " << a.travel.low << " to " << a.travel.high;
        if (a.samples) report << "  center " << a.center() << "  idle range "
                              << a.idle.low << " to " << a.idle.high
                              << "  jitter " << a.idle.high - a.idle.low;
        report << '\n';
    }
    for (int i = 0; i < nb; ++i)
        report << "Button " << i << "  presses " << presses[i] << '\n';
    saveReport(report.str());
    if (disconnected) throw std::runtime_error("Reconnect the joystick and run again.");
}
} // namespace

int main() {
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    int status = 0;
    try {
        if (!SDL_Init(SDL_INIT_JOYSTICK)) throw std::runtime_error(SDL_GetError());
        std::unique_ptr<SDL_Joystick, decltype(&SDL_CloseJoystick)> stick(
            SDL_OpenJoystick(selectDevice()), SDL_CloseJoystick);
        if (!stick) throw std::runtime_error(SDL_GetError());
        inspect(stick.get());
    } catch (const std::exception& e) {
        std::cerr << "Piper: " << e.what() << '\n';
        status = 1;
    }
    SDL_Quit();
    return status;
}
