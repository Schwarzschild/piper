#include "display.hpp"
#include <SDL3/SDL.h>
#include <array>
#include <memory>
#include <stdexcept>
#include <string_view>

namespace piper {
namespace {
void require(bool ok) { if (!ok) throw std::runtime_error(SDL_GetError()); }

struct EngineSound {
    SDL_AudioStream* stream = nullptr;
    double phase = 0;
    unsigned noise = 17;
    ~EngineSound() { SDL_DestroyAudioStream(stream); }
    bool open() {
        if (stream) return true;
        SDL_AudioSpec spec{SDL_AUDIO_F32, 1, 24000};
        if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) return false;
        stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
        return stream && SDL_ResumeAudioStreamDevice(stream);
    }
    void update(const Aircraft& a) {
        if (!stream) return;
        std::array<float, 512> samples;
        int queued = SDL_GetAudioStreamQueued(stream);
        while (queued >= 0 && queued < 6000) {
            for (auto& sample : samples) {
                phase = std::fmod(phase + 2 * pi * (a.rpm / 30) / 24000, 2 * pi);
                noise = 1664525u * noise + 1013904223u;
                double wind = (noise / 2147483648. - 1) * std::min(.038, a.speed() * .0006);
                double motor = sin(phase) + .6 * sin(phase * 2) + .3 * sin(phase * 3) + .17 * sin(phase * 5);
                sample = float(wind + motor * std::min(1., a.rpm / 500) * (.035 + .057 * a.power));
            }
            if (!SDL_PutAudioStreamData(stream, samples.data(), sizeof samples)) return;
            queued += sizeof samples;
        }
    }
};

struct Stick {
    std::unique_ptr<SDL_Joystick, decltype(&SDL_CloseJoystick)> device{nullptr, SDL_CloseJoystick};
    int centerX = 0, centerY = 0, throttle = 0;
    bool present() const { return device && SDL_JoystickConnected(device.get()); }
    int axis(int i) const { return SDL_GetJoystickAxis(device.get(), i); }
    bool button(int i) const { return device && SDL_GetJoystickButton(device.get(), i); }
    void center() {
        // Refuse to treat large startup deflections as a permanent center.
        centerX = std::abs(axis(0)) < 6000 ? axis(0) : 0;
        centerY = std::abs(axis(1)) < 6000 ? axis(1) : 0;
    }
    void discover(Panel& p) {
        device.reset();
        p.device = "Keyboard";
        int count = 0;
        auto ids = SDL_GetJoysticks(&count);
        for (int i = 0; i < count; ++i) {
            auto name = SDL_GetJoystickNameForID(ids[i]);
            if (!name || std::string_view(name).find("ST90") == std::string_view::npos) continue;
            device.reset(SDL_OpenJoystick(ids[i]));
            if (device && SDL_GetNumJoystickAxes(device.get()) >= 3 &&
                    SDL_GetNumJoystickButtons(device.get()) >= 3) {
                p.device = "Saitek ST90";
                center();
                throttle = axis(2);
                break;
            }
            device.reset();
        }
        SDL_free(ids);
    }
    double deflection(int index, int center) const {
        double delta = axis(index) - center;
        double full = delta < 0 ? 32768. + center : 32767. - center;
        double t = std::max(0., (std::abs(delta) / full - .06) / .94);
        return std::copysign(.65 * t + .35 * t * t * t, delta);
    }
    void sync(Controls& u, const Panel& p, bool force = false) {
        if (!device) return;
        int value = axis(2);
        if (force || std::abs(value - throttle) > 80 || (value != throttle && (value == -32768
                || value == 32767))) {
            throttle = value;
            u.throttle = (value + 32768.) / 65535.;
            if (p.reversed) u.throttle = 1. - u.throttle;
        }
    }
};

struct Session {
    Aircraft a;
    Controls u;
    Panel p;
    Stick stick;
    EngineSound audio;
    double noticeUntil = 0;
    bool running = true;

    void notify(std::string message) {
        p.notice = std::move(message);
        noticeUntil = SDL_GetTicks() + 2800;
    }
    void reset(Start start) {
        a.reset(start, u);
        p.start = start;
        p.paused = true;
        p.help = false;
        p.notice.clear();
        p.look = 0;
        if (stick.present()) stick.throttle = stick.axis(2);
    }
    void key(SDL_Scancode code, SDL_Window* window) {
        if (code == SDL_SCANCODE_H || (code == SDL_SCANCODE_ESCAPE && p.help)) {
            p.help = !p.help;
            return;
        }
        if (p.help) return;
        switch (code) {
            case SDL_SCANCODE_ESCAPE:
                running = false;
                break;
            case SDL_SCANCODE_SPACE:
                p.paused = !p.paused;
                break;
            case SDL_SCANCODE_R:
                reset(Start::runway);
                break;
            case SDL_SCANCODE_T:
                reset(Start::apron);
                break;
            case SDL_SCANCODE_F:
                reset(Start::final);
                break;
            case SDL_SCANCODE_A:
                u.assist = !u.assist;
                break;
            case SDL_SCANCODE_C:
                u.heat = !u.heat;
                break;
            case SDL_SCANCODE_E:
                u.engine = !u.engine;
                break;
            case SDL_SCANCODE_I:
                p.info = !p.info;
                break;
            case SDL_SCANCODE_M:
                p.sound = !p.sound && audio.open();
                notify(p.sound ? "Engine sound on" : "Sound off");
                break;
            case SDL_SCANCODE_V:
                p.view = View((int(p.view) + 1) % 3);
                break;
            case SDL_SCANCODE_K:
                if (stick.present()) { stick.center(); notify("Stick center sampled"); }
                else notify("No ST90 connected");
                break;
            case SDL_SCANCODE_Y:
                p.reversed = !p.reversed;
                stick.sync(u, p, true);
                notify(p.reversed ? "Throttle reversed" : "Throttle standard");
                break;
            case SDL_SCANCODE_F11:
                SDL_SetWindowFullscreen(window, !(SDL_GetWindowFlags(window)&SDL_WINDOW_FULLSCREEN));
                break;
            default:
                break;
        }
    }
    void inputs(double elapsed) {
        const bool* down = SDL_GetKeyboardState(nullptr);
        double roll = 0, pitch = 0;
        if (stick.present()) {
            roll = stick.deflection(0, stick.centerX);
            pitch = stick.deflection(1, stick.centerY);
            stick.sync(u, p);
        }
        int bank = down[SDL_SCANCODE_L] - down[SDL_SCANCODE_J];
        int elevator = down[SDL_SCANCODE_S] - down[SDL_SCANCODE_W];
        u.roll = approach(u.roll, bank ? .78 * bank : roll, elapsed * (bank ? 1.45 : 6.));
        u.pitch = approach(u.pitch, elevator ? .8 * elevator : pitch, elapsed * (elevator ? .85 : 4.));
        int pedals = down[SDL_SCANCODE_RIGHT] - down[SDL_SCANCODE_LEFT];
        u.rudder = approach(u.rudder, pedals, elapsed * (pedals ? 1.7 : 3.4));
        u.overrideRudder = pedals != 0 || std::abs(u.rudder) > .005;
        int trim = (down[SDL_SCANCODE_DOWN] || stick.button(2)) - (down[SDL_SCANCODE_UP] || stick.button(1));
        u.trim = unit(u.trim + trim * elapsed * .34);
        u.brake = approach(u.brake, down[SDL_SCANCODE_B] || stick.button(0) ? 1. : 0., elapsed * 1.9);
        u.throttle = clamp(u.throttle + (down[SDL_SCANCODE_X] - down[SDL_SCANCODE_Z]) * elapsed * .46, 0., 1.);
        p.look = (down[SDL_SCANCODE_RIGHTBRACKET] - down[SDL_SCANCODE_LEFTBRACKET]) * pi / 2;
    }
};

void run(SDL_Window* window, SDL_Renderer* renderer, Start start, bool chase) {
    require(SDL_SetRenderLogicalPresentation(renderer, width, height, SDL_LOGICAL_PRESENTATION_LETTERBOX));
    SDL_SetRenderVSync(renderer, 1);
    auto texture = std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)>(
                       SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, width, height),
                       SDL_DestroyTexture);
    require(texture != nullptr);
    SDL_SetTextureBlendMode(texture.get(), SDL_BLENDMODE_NONE);
    auto surface = std::unique_ptr<cairo_surface_t, decltype(&cairo_surface_destroy)>(
                       cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height), cairo_surface_destroy);
    auto c = std::unique_ptr<cairo_t, decltype(&cairo_destroy)>(cairo_create(surface.get()), cairo_destroy);
    Scene scene;
    Session s;
    if (chase) s.p.view = View::chase;
    s.stick.discover(s.p);
    s.reset(start);
    s.p.sound = s.audio.open();
    Uint64 last = SDL_GetTicksNS();
    double remainder = 0;
    while (s.running) {
        Uint64 frame = SDL_GetTicksNS();
        double elapsed = std::min(.075, (frame - last) * 1.e-9);
        last = frame;
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            switch (event.type) {
                case SDL_EVENT_QUIT:
                    s.running = false;
                    break;
                case SDL_EVENT_WINDOW_FOCUS_LOST:
                    s.p.paused = true;
                    break;
                case SDL_EVENT_KEY_DOWN:
                    if (!event.key.repeat) s.key(event.key.scancode, window);
                    break;
                case SDL_EVENT_MOUSE_MOTION:
                    SDL_ConvertEventToRenderCoordinates(renderer, &event);
                    s.p.mx = event.motion.x;
                    s.p.my = event.motion.y;
                    break;
                case SDL_EVENT_WINDOW_MOUSE_LEAVE:
                    s.p.my = -1;
                    break;
                case SDL_EVENT_JOYSTICK_ADDED:
                    if (!s.stick.present()) s.stick.discover(s.p);
                    break;
                case SDL_EVENT_JOYSTICK_REMOVED:
                    if (s.stick.device && !s.stick.present()) {
                        s.p.paused = true;
                        s.stick.discover(s.p);
                        s.notify("Joystick disconnected   /   Space to resume");
                    }
                    break;
                default:
                    break;
            }
        }
        if (SDL_GetTicks() > s.noticeUntil) s.p.notice.clear();
        if (!s.p.help && (SDL_GetWindowFlags(window)&SDL_WINDOW_INPUT_FOCUS)) s.inputs(elapsed);
        if (!s.p.paused && !s.p.help && s.a.damage.empty()) {
            remainder += elapsed;
            while (remainder >= dt) {
                s.a.step(s.u);
                remainder -= dt;
            }
            if (s.p.sound) s.audio.update(s.a);
        } else remainder = 0;
        scene.draw(c.get(), s.a, s.p);
        cockpit(c.get(), s.a, s.u, s.p);
        cairo_surface_flush(surface.get());
        require(SDL_UpdateTexture(texture.get(), nullptr, cairo_image_surface_get_data(surface.get()),
                                  cairo_image_surface_get_stride(surface.get())));
        SDL_RenderClear(renderer);
        require(SDL_RenderTexture(renderer, texture.get(), nullptr, nullptr));
        require(SDL_RenderPresent(renderer));
        Uint64 used = SDL_GetTicksNS() - frame;
        if (used < 16000000) SDL_DelayNS(16000000 - used);
    }
}
} // namespace

int fly(Start start, bool chase) {
    struct Quit { ~Quit() {SDL_Quit();} } quit;
    require(SDL_Init(SDL_INIT_VIDEO));
    SDL_InitSubSystem(SDL_INIT_JOYSTICK);
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    require(SDL_CreateWindowAndRenderer("Piper  /  J-3 Cub", width, height,
                                        SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY, &window, &renderer));
    run(window, renderer, start, chase);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    return 0;
}
}
