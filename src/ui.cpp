#include "ui.hpp"
#include "pianoLayout.hpp"

#include <algorithm>
#include <cctype>
#include <cfloat>
#include <cstdio>
#include <map>
#include <utility>

namespace CT = ChordTheory;

// On a Mac, taking over the whole monitor leaves a stretched, blurry picture
// when the player leaves fullscreen. So there the "Fullscreen" button just
// maximizes the window and restores it, which is reliable.
#if defined(__APPLE__) || defined(CHORD_USE_MAXIMIZE)
#define CHORD_MAXIMIZE_INSTEAD 1
#endif

// ------------------------------------------------------------------ palette
// One small set of colors used everywhere, so the whole window looks alike.

static const ImU32 COLOR_BG = IM_COL32(15, 17, 24, 255);
static const ImU32 COLOR_CARD = IM_COL32(24, 28, 38, 255);
static const ImU32 COLOR_CARD_BORDER = IM_COL32(46, 52, 70, 255);
static const ImU32 COLOR_TEXT = IM_COL32(228, 232, 242, 255);
static const ImU32 COLOR_MUTED = IM_COL32(132, 141, 164, 255);
static const ImU32 COLOR_ACCENT = IM_COL32(96, 165, 250, 255);
static const ImU32 COLOR_GOLD = IM_COL32(250, 204, 21, 255);
static const ImU32 COLOR_GREEN = IM_COL32(74, 222, 128, 255);
static const ImU32 COLOR_AMBER = IM_COL32(251, 191, 36, 255);
static const ImU32 COLOR_DARK_TEXT = IM_COL32(15, 18, 28, 255);

// Piano keys.
static const ImU32 KEY_WHITE = IM_COL32(248, 249, 252, 255);
static const ImU32 KEY_WHITE_SHADE = IM_COL32(220, 225, 234, 255);
static const ImU32 KEY_WHITE_PRESSED = IM_COL32(128, 188, 252, 255);
static const ImU32 KEY_WHITE_PRESSED_SHADE = IM_COL32(86, 150, 236, 255);
static const ImU32 KEY_WHITE_GLOW = IM_COL32(253, 238, 160, 255);
static const ImU32 KEY_WHITE_GLOW_SHADE = IM_COL32(246, 214, 96, 255);
static const ImU32 KEY_BLACK = IM_COL32(30, 32, 42, 255);
static const ImU32 KEY_BLACK_SHINE = IM_COL32(58, 62, 78, 255);
static const ImU32 KEY_BLACK_PRESSED = IM_COL32(59, 130, 246, 255);
static const ImU32 KEY_BLACK_GLOW = IM_COL32(222, 172, 22, 255);
static const ImU32 KEY_EDGE = IM_COL32(150, 157, 175, 255);
static const ImU32 KEY_LABEL = IM_COL32(112, 119, 138, 255);
static const ImU32 PIANO_CASE = IM_COL32(11, 13, 19, 255);

// One color per chord type, used for the dots, the chips and the legend.
static ImU32 typeColor(int typeIndex) {
    switch (typeIndex) {
        case CT::MAJOR: return IM_COL32(96, 165, 250, 255);       // blue
        case CT::MINOR: return IM_COL32(251, 146, 60, 255);       // orange
        case CT::DIMINISHED: return IM_COL32(192, 132, 252, 255); // purple
        case CT::AUGMENTED: return IM_COL32(74, 222, 128, 255);   // green
        default: return IM_COL32(200, 200, 200, 255);
    }
}

static ImVec4 vec4(ImU32 color) {
    return ImGui::ColorConvertU32ToFloat4(color);
}

static ImVec2 add(ImVec2 a, float x, float y) {
    return ImVec2(a.x + x, a.y + y);
}

// Text drawn at a given size (used for the big chord name and the title).
static float textWidth(float size, const char* text) {
    return ImGui::GetFont()->CalcTextSizeA(size, FLT_MAX, 0.0f, text).x;
}

// ------------------------------------------------ computer keyboard as piano

static const char* computerKeyLetter(int note) {
    return PianoInput::computerKeyLetter(note);
}

// "C4 E4 G4" for a list of notes.
static std::string noteNames(const std::vector<int>& notes) {
    std::string text;
    for (int note : notes) {
        if (!text.empty()) {
            text += " ";
        }
        text += PianoLayout::noteName(note);
    }
    return text;
}

// ------------------------------------------------------------ look and feel

// Use a clean system font if one is found. If not, ImGui's built-in font is
// used, so the program still works everywhere.
static void loadFont() {
    const char* candidates[] = {
        "/System/Library/Fonts/SFNS.ttf",                      // macOS
        "/System/Library/Fonts/Helvetica.ttc",                 // macOS
        "/Library/Fonts/Arial.ttf",                            // macOS
        "C:\\Windows\\Fonts\\segoeui.ttf",                     // Windows
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",     // Linux
        "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
    };
    ImGuiIO& io = ImGui::GetIO();
    for (const char* path : candidates) {
        if (FILE* file = std::fopen(path, "rb")) {
            std::fclose(file);
            if (io.Fonts->AddFontFromFileTTF(path, 16.0f) != nullptr) {
                return;
            }
        }
    }
}

static void applyTheme() {
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();

    style.WindowPadding = ImVec2(16.0f, 12.0f);
    style.FramePadding = ImVec2(10.0f, 6.0f);
    style.ItemSpacing = ImVec2(10.0f, 8.0f);
    style.ItemInnerSpacing = ImVec2(8.0f, 6.0f);
    style.WindowRounding = 0.0f;
    style.ChildRounding = 12.0f;
    style.FrameRounding = 8.0f;
    style.PopupRounding = 12.0f;
    style.GrabRounding = 8.0f;
    style.ChildBorderSize = 1.0f;
    style.WindowBorderSize = 0.0f;
    style.FrameBorderSize = 0.0f;

    ImVec4* c = style.Colors;
    c[ImGuiCol_WindowBg] = vec4(COLOR_BG);
    c[ImGuiCol_ChildBg] = vec4(COLOR_CARD);
    c[ImGuiCol_PopupBg] = vec4(IM_COL32(22, 25, 34, 255));
    c[ImGuiCol_Border] = vec4(COLOR_CARD_BORDER);
    c[ImGuiCol_Separator] = vec4(COLOR_CARD_BORDER);
    c[ImGuiCol_Text] = vec4(COLOR_TEXT);
    c[ImGuiCol_TextDisabled] = vec4(COLOR_MUTED);
    c[ImGuiCol_FrameBg] = vec4(IM_COL32(33, 38, 52, 255));
    c[ImGuiCol_FrameBgHovered] = vec4(IM_COL32(44, 51, 70, 255));
    c[ImGuiCol_FrameBgActive] = vec4(IM_COL32(54, 62, 86, 255));
    c[ImGuiCol_Button] = vec4(IM_COL32(40, 47, 64, 255));
    c[ImGuiCol_ButtonHovered] = vec4(IM_COL32(56, 65, 88, 255));
    c[ImGuiCol_ButtonActive] = vec4(IM_COL32(74, 86, 116, 255));
    c[ImGuiCol_CheckMark] = vec4(COLOR_ACCENT);
    c[ImGuiCol_Header] = ImVec4(0.38f, 0.65f, 0.98f, 0.20f);
    c[ImGuiCol_HeaderHovered] = ImVec4(0.38f, 0.65f, 0.98f, 0.32f);
    c[ImGuiCol_HeaderActive] = ImVec4(0.38f, 0.65f, 0.98f, 0.45f);
    c[ImGuiCol_ModalWindowDimBg] = ImVec4(0.0f, 0.0f, 0.0f, 0.62f);
}

// A card is a rounded box with a small grey title and a thin line under it.
// Every box in the window is a card, so they all look the same.
static void beginCard(const char* id, ImVec2 size, const char* title) {
    ImGui::BeginChild(id, size, ImGuiChildFlags_Borders,
                      ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    if (title != nullptr) {
        ImGui::PushStyleColor(ImGuiCol_Text, vec4(COLOR_MUTED));
        ImGui::TextUnformatted(title);
        ImGui::PopStyleColor();
        ImGui::Separator();
        ImGui::Spacing();
    }
}

// A smaller grey heading inside a card.
static void subTitle(const char* text) {
    ImGui::PushStyleColor(ImGuiCol_Text, vec4(COLOR_MUTED));
    ImGui::TextUnformatted(text);
    ImGui::PopStyleColor();
}

// Same, but the text wraps to the next line if the card is narrow.
static void subTitleWrapped(const char* text) {
    ImGui::PushStyleColor(ImGuiCol_Text, vec4(COLOR_MUTED));
    ImGui::TextWrapped("%s", text);
    ImGui::PopStyleColor();
}

// ------------------------------------------------------------------- setup

void UI::GlfwErrorCallback(int error, const char* description) {
    std::fprintf(stderr, "GLFW error %d: %s\n", error, description);
}

bool UI::setup_glfw(const char* &glslVersion, GLFWwindow* &window) {
    glfwSetErrorCallback(UI::GlfwErrorCallback);

    if (!glfwInit()) {
        return false;
    }

#if defined(__APPLE__)
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);

    glslVersion = "#version 150";
#else
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    glslVersion = "#version 330";
#endif

    // Start at 1280 x 880, or a bit smaller if the screen is small.
    int startWidth = 1280;
    int startHeight = 920;
    int areaX = 0;
    int areaY = 0;
    int areaWidth = 0;
    int areaHeight = 0;
    glfwGetMonitorWorkarea(glfwGetPrimaryMonitor(), &areaX, &areaY, &areaWidth, &areaHeight);
    if (areaWidth > 0 && areaHeight > 0) {
        startWidth = std::min(startWidth, static_cast<int>(areaWidth * 0.92));
        startHeight = std::min(startHeight, static_cast<int>(areaHeight * 0.92));
    }

    window = glfwCreateWindow(startWidth, startHeight, "ChordCompanion", nullptr, nullptr);

    if (window == nullptr) {
        glfwTerminate();
        return false;
    }

    // The window can be resized, down to a narrow, phone-like shape.
    glfwSetWindowSizeLimits(window, 380, 520, GLFW_DONT_CARE, GLFW_DONT_CARE);

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    return true;
}

void UI::setup() {
    const char* glslVersion = nullptr;
    if (!setup_glfw(glslVersion, window)) {
        std::fprintf(stderr, "UI: GLFW failed to set up\n");
        window = nullptr;
        return;
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.IniFilename = nullptr;  // do not create an imgui.ini file

    loadFont();
    applyTheme();

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init(glslVersion);
}

void UI::setChordLabel(std::string newLabel) {
    // An empty label would leave a blank space, so show "--" instead.
    chordLabel = newLabel.empty() ? "--" : std::move(newLabel);
}

void UI::setConnectionStatus(std::string newStatus, bool isConnected) {
    connectionStatus = std::move(newStatus);
    connected = isConnected;
}

void UI::setIdleSeconds(double seconds) {
    idleSeconds = seconds;
}

void UI::setLearnerMode(bool learner) {
    changeMode(learner ? Mode::Learner : Mode::Player);
}

// Switching mode clears everything the old mode was showing.
void UI::changeMode(Mode newMode) {
    mode = newMode;
    session.resetTeaching(ImGui::GetCurrentContext() ? ImGui::GetTime() : 0.0);
}

bool UI::shouldClose() const {
    return window == nullptr || glfwWindowShouldClose(window);
}

std::unordered_set<int> UI::getMouseKeys() const {
    return input.mouseKeys;
}

// -------------------------------------------------------------- main frame

void UI::toggleFullscreen() {
    if (window == nullptr) {
        return;
    }
#ifdef CHORD_MAXIMIZE_INSTEAD
    if (!fullscreen) {
        glfwMaximizeWindow(window);
    } else {
        glfwRestoreWindow(window);
    }
    return;
#endif
    if (!fullscreen) {
        glfwGetWindowPos(window, &windowedX, &windowedY);
        glfwGetWindowSize(window, &windowedW, &windowedH);
        GLFWmonitor* monitor = glfwGetPrimaryMonitor();
        const GLFWvidmode* videoMode = glfwGetVideoMode(monitor);
        if (monitor != nullptr && videoMode != nullptr) {
            glfwSetWindowMonitor(window, monitor, 0, 0, videoMode->width, videoMode->height,
                                 videoMode->refreshRate);
            fullscreen = true;
        }
    } else {
        glfwSetWindowMonitor(window, nullptr, windowedX, windowedY, windowedW, windowedH, 0);
        fullscreen = false;
    }
}

// The text shown in the big chord name: the app's label, or the UI's own.
std::string UI::displayLabel() const {
    if (chordLabel == "--" && session.currentChord.found) {
        return CT::chordName(session.currentChord.rootPc, session.currentChord.typeIndex);
    }
    return chordLabel;
}

std::unordered_set<int> UI::update(std::unordered_set<int> pressedKeys) {
    if (window == nullptr) {
        input.mouseKeys.clear();
        input.mouseLatched.clear();
        input.computerKeys.clear();
        return {};
    }

    // Do not draw while the window is minimized.
    if (glfwGetWindowAttrib(window, GLFW_ICONIFIED)) {
        glfwWaitEventsTimeout(0.1);
        input.mouseKeys.clear();
        input.mouseLatched.clear();
        input.computerKeys.clear();
        return {};
    }

    glfwPollEvents();

#ifdef CHORD_MAXIMIZE_INSTEAD
    // The green window button can also maximize, so follow the real state.
    fullscreen = (glfwGetWindowAttrib(window, GLFW_MAXIMIZED) == GLFW_TRUE);
#endif

    // Changing fullscreen is done here, between frames.
    if (wantFullscreenToggle) {
        toggleFullscreen();
        wantFullscreenToggle = false;
    }

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    // Shortcuts: B = big keyboard, F11 = fullscreen, Esc = go back.
    if (mode != Mode::Unset) {
        if (ImGui::IsKeyPressed(ImGuiKey_F11, false)) {
            wantFullscreenToggle = true;
        }
        if (ImGui::IsKeyPressed(ImGuiKey_B, false) && input.computerKeys.empty()) {
            bigKeyboard = !bigKeyboard;
        }
        if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
            if (bigKeyboard) {
                bigKeyboard = false;
            } else if (fullscreen) {
                wantFullscreenToggle = true;
            }
        }
    }

    // One window fills the whole app. Everything else is a card inside it.
    ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);

    // A narrow window (like a phone held upright) gets one column of cards.
    narrow = viewport->WorkSize.x < 980.0f;

    // The window can scroll up and down if the cards do not all fit.
    ImGui::Begin("ChordCompanion", nullptr,
        ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar);

    drawHeader();

    // The keys to draw as pressed: the MIDI keyboard's keys, the computer
    // keyboard's keys and the keys held with the mouse.
    updateComputerKeys();
    // pressedKeys comes from the backend (MIDI + keys the UI sent earlier).
    // Draw everything together, but only return the keys the UI owns.
    pressedKeys = input.allPressed(pressedKeys);

    drawModeBar();

    updateAnalysis(pressedKeys);
    computeGlow(pressedKeys);

    float spacing = ImGui::GetStyle().ItemSpacing.x;
    float fullWidth = ImGui::GetContentRegionAvail().x;
    bool learning = (mode == Mode::Learner);

    if (bigKeyboard) {
        // Big keyboard: the chord name on a slim strip, the piano fills the rest.
        drawChordStrip(pressedKeys, ImVec2(0, 64));
        drawPianoBox(pressedKeys, ImVec2(0, 0));
    } else if (narrow) {
        // One column, from top to bottom. The window scrolls.
        drawStatusBox(ImVec2(0, 142));
        drawChordBox(pressedKeys, ImVec2(0, 142));
        drawHistoryRow();

        float pianoScale = std::max(0.4f, (fullWidth - 56.0f) / (PianoLayout::WHITE_KEY_COUNT * PianoLayout::WHITE_KEY_WIDTH));
        drawPianoBox(pressedKeys, ImVec2(0, PianoLayout::WHITE_KEY_HEIGHT * pianoScale + (learning ? 160.0f : 110.0f)));
        if (learning) {
            drawChordHelperBox(pressedKeys, ImVec2(0, 270));
            drawSuggestionBox(ImVec2(0, 260));
            drawInversionBox(ImVec2(0, 240));
        }
    } else {
        // Row 1: connection status and the detected chord.
        float statusWidth = 310.0f;
        drawStatusBox(ImVec2(statusWidth, 142));
        ImGui::SameLine();
        drawChordBox(pressedKeys, ImVec2(fullWidth - statusWidth - spacing, 142));

        // Row 2: the chords played so far.
        drawHistoryRow();

        if (learning) {
            // The piano gets the full width and most of the height. Three
            // cards sit side by side below it.
            float remaining = ImGui::GetContentRegionAvail().y;
            float gap = ImGui::GetStyle().ItemSpacing.y;
            float lastRow = 270.0f;
            float pianoRow = std::max(290.0f, std::min(remaining - lastRow - gap, 600.0f));
            drawPianoBox(pressedKeys, ImVec2(0, pianoRow));

            float rowHeight = std::max(lastRow, remaining - pianoRow - gap);
            float ideasWidth = fullWidth * 0.36f;
            float helperWidth = fullWidth * 0.33f;
            float inversionWidth = fullWidth - ideasWidth - helperWidth - spacing * 2.0f;
            drawSuggestionBox(ImVec2(ideasWidth, rowHeight));
            ImGui::SameLine();
            drawChordHelperBox(pressedKeys, ImVec2(helperWidth, rowHeight));
            ImGui::SameLine();
            drawInversionBox(ImVec2(inversionWidth, rowHeight));
        } else {
            // Player mode: a big piano and nothing else, no colors, no ideas.
            drawPianoBox(pressedKeys, ImVec2(0, 0));
        }
    }

    // The first time, ask what the player wants to do.
    drawModeChooser();

    ImGui::End();

    drawNotice();

    ImGui::Render();

    int framebufferWidth = 0;
    int framebufferHeight = 0;
    glfwGetFramebufferSize(window, &framebufferWidth, &framebufferHeight);

    ImVec4 background = vec4(COLOR_BG);
    glViewport(0, 0, framebufferWidth, framebufferHeight);
    glClearColor(background.x, background.y, background.z, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

    glfwSwapBuffers(window);

    // Never feed externally supplied notes back into UI ownership.
    if (shouldClose() || !glfwGetWindowAttrib(window, GLFW_FOCUSED)) {
        input.mouseKeys.clear();
        input.mouseLatched.clear();
        input.computerKeys.clear();
        return {};
    }
    return input.allPressed({});   // only the mouse and computer keyboard keys
}

void UI::shutdown() {
    if (window == nullptr) {
        return;
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    glfwDestroyWindow(window);
    glfwTerminate();
    window = nullptr;
}

// ---------------------------------------------------------------- analysis

static ImGuiKey imguiKeyFor(char letter) {
    if (letter == ';') {
        return ImGuiKey_Semicolon;
    }
    return static_cast<ImGuiKey>(ImGuiKey_A + (letter - 'A'));
}

void UI::updateComputerKeys() {
    // Z and X switch between two octaves, so every piano key can be reached.
    if (ImGui::IsKeyPressed(ImGuiKey_Z, false)) {
        input.setHighOctave(false);
    }
    if (ImGui::IsKeyPressed(ImGuiKey_X, false)) {
        input.setHighOctave(true);
    }

    std::vector<char> held;
    for (const PianoInput::ComputerKeyDef& k : PianoInput::computerKeys()) {
        if (ImGui::IsKeyDown(imguiKeyFor(k.letter[0]))) {
            held.push_back(k.letter[0]);
        }
    }
    input.updateComputer(held);
}

// All the teaching logic lives in learningSession.hpp (no ImGui, so it can be
// unit tested). This just hands it the keys and the time.
void UI::updateAnalysis(const std::unordered_set<int>& pressedKeys) {
    session.update(pressedKeys, ImGui::GetTime(), mode == Mode::Learner, autoSuggest, idleSeconds);
    if (session.movedOn) {
        exampleRootPc = -1;       // the inversion box follows the played chord again
        session.movedOn = false;
    }
}

void UI::computeGlow(const std::unordered_set<int>& pressedKeys) {
    Learning::Glow glow = Learning::glowFor(session, pressedKeys, mode == Mode::Learner);
    glowNotes = glow.notes;
    glowCaption = glow.caption;
}

// ------------------------------------------------------------------- mode

void UI::drawModeChooser() {
    if (mode != Mode::Unset) {
        return;
    }
    if (!ImGui::IsPopupOpen("Choose your mode")) {
        ImGui::OpenPopup("Choose your mode");
    }

    ImVec2 center = ImGui::GetMainViewport()->GetCenter();
    ImGui::SetNextWindowPos(center, ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(24.0f, 20.0f));
    if (ImGui::BeginPopupModal("Choose your mode", nullptr,
                               ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove |
                               ImGuiWindowFlags_NoTitleBar)) {
        ImGui::Text("How do you want to use ChordCompanion?");
        ImGui::PushStyleColor(ImGuiCol_Text, vec4(COLOR_MUTED));
        ImGui::TextUnformatted("You can switch any time from the bar at the top.");
        ImGui::PopStyleColor();
        ImGui::Spacing();
        ImGui::Spacing();

        if (ImGui::Button("Learner\n\nColors, ideas and\ntips while I play", ImVec2(250, 110))) {
            changeMode(Mode::Learner);
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Player\n\nJust the piano.\nNo colors, no ideas", ImVec2(250, 110))) {
            changeMode(Mode::Player);
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar();
}

void UI::drawHeader() {
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    ImVec2 position = ImGui::GetCursorScreenPos();
    float titleSize = 28.0f;

    float chordWidth = textWidth(titleSize, "Chord");
    drawList->AddText(ImGui::GetFont(), titleSize, position, COLOR_TEXT, "Chord");
    drawList->AddText(ImGui::GetFont(), titleSize, add(position, chordWidth, 0.0f), COLOR_ACCENT,
                      "Companion");

    // Short line on the right so the title bar does not look empty.
    if (!narrow) {
        const char* tagline = "Play, learn and explore chords";
        float taglineWidth = textWidth(ImGui::GetFontSize(), tagline);
        float right = position.x + ImGui::GetContentRegionAvail().x;
        drawList->AddText(ImGui::GetFont(), ImGui::GetFontSize(),
                          ImVec2(right - taglineWidth, position.y + 10.0f), COLOR_MUTED, tagline);
    }

    ImGui::Dummy(ImVec2(0.0f, titleSize + 2.0f));
}

void UI::drawModeBar() {
    // A narrow window gets three short lines instead of one long one.
    beginCard("ModeBar", ImVec2(0, narrow ? 138.0f : 48.0f), nullptr);

    ImGui::AlignTextToFramePadding();
    ImGui::PushStyleColor(ImGuiCol_Text, vec4(COLOR_MUTED));
    ImGui::TextUnformatted("MODE");
    ImGui::PopStyleColor();
    ImGui::SameLine();

    // A button that is drawn in blue while it is "on".
    auto toggleButton = [&](const char* label, bool on) {
        if (on) {
            ImGui::PushStyleColor(ImGuiCol_Button, vec4(COLOR_ACCENT));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, vec4(COLOR_ACCENT));
            ImGui::PushStyleColor(ImGuiCol_Text, vec4(COLOR_DARK_TEXT));
        }
        bool clicked = ImGui::Button(label);
        if (on) {
            ImGui::PopStyleColor(3);
        }
        return clicked;
    };

    if (toggleButton("Learner", mode == Mode::Learner) && mode != Mode::Learner) {
        changeMode(Mode::Learner);
    }
    ImGui::SameLine();
    if (toggleButton("Player", mode == Mode::Player) && mode != Mode::Player) {
        changeMode(Mode::Player);
    }
    if (!narrow) {
        ImGui::SameLine();
    }

    // Note names on the keys: useful in both modes.
    ImGui::Checkbox("Note names", &showNoteNames);
    ImGui::SameLine();

    if (mode == Mode::Learner) {
        ImGui::Checkbox("Ideas when I pause", &autoSuggest);
        ImGui::SameLine();
        ImGui::Checkbox("Color dots", &showDots);
    } else if (mode == Mode::Player) {
        ImGui::AlignTextToFramePadding();
        ImGui::PushStyleColor(ImGuiCol_Text, vec4(COLOR_MUTED));
        ImGui::TextUnformatted("Just play. No colors or ideas.");
        ImGui::PopStyleColor();
    }

    // Buttons for the size of the keyboard. On a wide window they sit at the
    // right edge, on a narrow one they get their own line.
    const char* bigLabel = bigKeyboard ? "Exit big keyboard" : "Big keyboard";
#ifdef CHORD_MAXIMIZE_INSTEAD
    const char* fullLabel = fullscreen ? "Restore window" : "Maximize window";
#else
    const char* fullLabel = fullscreen ? "Exit fullscreen" : "Fullscreen";
#endif
    const char* releaseLabel = "Release all keys";
    if (!narrow) {
        float padding = ImGui::GetStyle().FramePadding.x * 2.0f;
        float gap = ImGui::GetStyle().ItemSpacing.x;
        float total = ImGui::CalcTextSize(bigLabel).x + ImGui::CalcTextSize(fullLabel).x +
                      ImGui::CalcTextSize(releaseLabel).x + padding * 3.0f + gap * 2.0f;
        ImGui::SameLine();
        ImGui::SetCursorPosX(ImGui::GetWindowContentRegionMax().x - total);
    }

    if (toggleButton(bigLabel, bigKeyboard)) {
        bigKeyboard = !bigKeyboard;
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Make the piano fill the window (shortcut: B, Esc to go back)");
    }
    ImGui::SameLine();
    if (toggleButton(fullLabel, fullscreen)) {
        wantFullscreenToggle = true;
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Make the window fill the screen (shortcut: F11)");
    }
    ImGui::SameLine();
    if (ImGui::Button(releaseLabel)) {
        input.releaseMouseKeys();
    }

    ImGui::EndChild();
}

// A slim strip used in big keyboard mode: the chord name and the pressed notes.
void UI::drawChordStrip(const std::unordered_set<int>& pressedKeys, ImVec2 size) {
    beginCard("ChordStrip", size, nullptr);

    std::string label = displayLabel();
    bool hasChord = (label != "--");
    ImU32 labelColor = COLOR_MUTED;
    if (hasChord) {
        labelColor = (mode == Mode::Learner && session.currentChord.found) ? typeColor(session.currentChord.typeIndex)
                                                                    : COLOR_ACCENT;
    }

    ImDrawList* drawList = ImGui::GetWindowDrawList();
    ImVec2 position = ImGui::GetCursorScreenPos();
    float bigSize = 30.0f;
    drawList->AddText(ImGui::GetFont(), bigSize, position, labelColor, label.c_str());
    ImGui::Dummy(ImVec2(textWidth(bigSize, label.c_str()) + 18.0f, bigSize));
    ImGui::SameLine();

    std::vector<int> lit = PianoLayout::keysToHighlight(pressedKeys);
    std::string notes = lit.empty() ? "Press keys to start" : PianoLayout::describeKeys(lit);
    if (session.currentChord.found) {
        notes += "   (" + CT::inversionName(session.currentChord.inversion) + ")";
    }
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (bigSize - ImGui::GetTextLineHeight()) * 0.5f);
    ImGui::PushStyleColor(ImGuiCol_Text, vec4(COLOR_MUTED));
    ImGui::TextUnformatted(notes.c_str());
    ImGui::PopStyleColor();

    ImGui::EndChild();
}

// A small box at the side. It never blocks the playing: the player can ignore
// it, and it fades away by itself.
void UI::drawNotice() {
    if (!session.noticeVisible || mode != Mode::Learner) {
        return;
    }

    ImGuiViewport* viewport = ImGui::GetMainViewport();
    float margin = 20.0f;
    if (narrow) {
        ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x - margin,
                                       viewport->WorkPos.y + viewport->WorkSize.y - margin),
                                ImGuiCond_Always, ImVec2(1.0f, 1.0f));
    } else {
        ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x - margin,
                                       viewport->WorkPos.y + 116.0f),
                                ImGuiCond_Always, ImVec2(1.0f, 0.0f));
    }

    float wrapWidth = std::min(380.0f, viewport->WorkSize.x - 80.0f);

    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 12.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.5f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16.0f, 14.0f));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, vec4(IM_COL32(32, 28, 20, 245)));
    ImGui::PushStyleColor(ImGuiCol_Border, vec4(COLOR_AMBER));

    ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                             ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
                             ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
                             ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav;
    if (ImGui::Begin("OutsideKeyNotice", nullptr, flags)) {
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + wrapWidth);

        ImGui::TextColored(vec4(COLOR_AMBER), "Outside the key");
        ImGui::PushStyleColor(ImGuiCol_Text, vec4(COLOR_MUTED));
        ImGui::TextWrapped("%s is not in %s major. That is fine, keep playing.",
                           CT::chordName(session.noticeChord.rootPc, session.noticeChord.typeIndex).c_str(),
                           CT::pitchClassName(session.noticeKeyPc).c_str());
        ImGui::PopStyleColor();
        ImGui::Spacing();

        if (ImGui::Button("Keep playing")) {
            session.noticeVisible = false;
        }
        ImGui::SameLine();
        if (ImGui::Button("Start fresh here")) {
            session.startFreshHere();
        }

        ImGui::PopTextWrapPos();
    }
    ImGui::End();

    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar(3);
}

// ------------------------------------------------------------------- cards

void UI::drawStatusBox(ImVec2 size) {
    beginCard("MidiInputBox", size, "MIDI INPUT");

    // A colored dot and a word: green = connected, amber = not connected.
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos();
    float line = ImGui::GetTextLineHeight();
    drawList->AddCircleFilled(ImVec2(p.x + 6.0f, p.y + line * 0.5f), 5.0f,
                              connected ? COLOR_GREEN : COLOR_AMBER);
    ImGui::Dummy(ImVec2(18.0f, line));
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Text, vec4(connected ? COLOR_GREEN : COLOR_AMBER));
    ImGui::TextUnformatted(connected ? "Connected" : "Not connected");
    ImGui::PopStyleColor();

    ImGui::TextWrapped("%s", connectionStatus.c_str());

    ImGui::PushStyleColor(ImGuiCol_Text, vec4(COLOR_MUTED));
    ImGui::TextWrapped("No MIDI? Click the piano or press A W S E D F. Z / X = octave (%s).",
                       input.octaveShift == 0 ? "low" : "high");
    ImGui::PopStyleColor();

    ImGui::EndChild();
}

void UI::drawChordBox(const std::unordered_set<int>& pressedKeys, ImVec2 size) {
    beginCard("ChordBox", size, "DETECTED CHORD");

    // The label comes from the app (ChordLogic). If it has none yet, the UI
    // names the chord itself so this box still teaches something.
    std::string label = chordLabel;
    if (label == "--" && session.currentChord.found) {
        label = CT::chordName(session.currentChord.rootPc, session.currentChord.typeIndex);
    }
    bool hasChord = (label != "--");

    // The chord name is drawn much bigger than normal text. In Learner mode
    // it takes the color of the chord type (blue major, orange minor, ...).
    ImU32 labelColor = COLOR_MUTED;
    if (hasChord) {
        labelColor = (mode == Mode::Learner && session.currentChord.found) ? typeColor(session.currentChord.typeIndex)
                                                                    : COLOR_ACCENT;
    }
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    ImVec2 position = ImGui::GetCursorScreenPos();
    float bigSize = 44.0f;
    drawList->AddText(ImGui::GetFont(), bigSize, position, labelColor, label.c_str());
    ImGui::Dummy(ImVec2(0.0f, bigSize + 2.0f));

    // Under the name: the notes that are pressed, and the inversion.
    std::vector<int> lit = PianoLayout::keysToHighlight(pressedKeys);
    if (lit.empty()) {
        subTitle("Press keys to start");
    } else {
        ImGui::AlignTextToFramePadding();
        subTitle(PianoLayout::describeKeys(lit).c_str());
        if (session.currentChord.found) {
            ImGui::SameLine();
            ImGui::TextUnformatted(" ");
            ImGui::SameLine();
            ImDrawList* list = ImGui::GetWindowDrawList();
            std::string text = CT::inversionName(session.currentChord.inversion);
            ImVec2 textSize = ImGui::CalcTextSize(text.c_str());
            ImVec2 chipPosition = ImGui::GetCursorScreenPos();
            ImVec2 chipSize(textSize.x + 20.0f, 24.0f);
            list->AddRect(chipPosition, add(chipPosition, chipSize.x, chipSize.y), COLOR_MUTED, 12.0f, 0, 1.2f);
            list->AddText(add(chipPosition, 10.0f, (chipSize.y - textSize.y) * 0.5f), COLOR_MUTED, text.c_str());
            ImGui::Dummy(chipSize);
        }
    }

    ImGui::EndChild();
}

// A rounded label that is drawn with the draw list. style: 0 = plain text,
// 1 = outline only, 2 = filled.
static void drawChip(const std::string& text, ImU32 color, int style) {
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    ImVec2 textSize = ImGui::CalcTextSize(text.c_str());
    ImVec2 position = ImGui::GetCursorScreenPos();
    float padding = (style == 0) ? 2.0f : 12.0f;
    ImVec2 size(textSize.x + padding * 2.0f, 28.0f);
    ImVec2 end = add(position, size.x, size.y);

    if (style == 2) {
        drawList->AddRectFilled(position, end, color, 14.0f);
    } else if (style == 1) {
        drawList->AddRect(position, end, color, 14.0f, 0, 1.5f);
    }
    drawList->AddText(add(position, padding, (size.y - textSize.y) * 0.5f),
                      style == 2 ? COLOR_DARK_TEXT : (style == 1 ? color : COLOR_MUTED),
                      text.c_str());
    ImGui::Dummy(size);
    ImGui::SameLine();
}

void UI::drawHistoryRow() {
    beginCard("HistoryRow", ImVec2(0, 52), nullptr);

    drawChip("YOU PLAYED", COLOR_MUTED, 0);

    if (session.history.empty()) {
        drawChip("Play a chord to start", COLOR_MUTED, 0);
    }
    // A narrow window only has room for the last few chords.
    size_t firstShown = (narrow && session.history.size() > 4) ? session.history.size() - 4 : 0;
    for (size_t i = firstShown; i < session.history.size(); i++) {
        const CT::PlayedChord& chord = session.history[i];
        bool isLast = (i + 1 == session.history.size());
        // Player mode keeps the chips plain: no colors.
        ImU32 chipColor = (mode == Mode::Learner) ? typeColor(chord.typeIndex)
                                                  : IM_COL32(150, 175, 210, 255);
        drawChip(CT::chordShortName(chord.rootPc, chord.typeIndex), chipColor, isLast ? 2 : 1);
    }

    if (mode == Mode::Learner && session.suggestionsVisible && session.suggestedByPause) {
        char text[96];
        std::snprintf(text, sizeof(text), "paused %d seconds, ideas are below",
                      static_cast<int>(idleSeconds));
        drawChip(text, COLOR_AMBER, 1);
    }

    if (session.keyPc >= 0) {
        std::string text = (session.history.size() >= 3 ? "Key: " : "Key guess: ") +
                           CT::pitchClassName(session.keyPc) + " major";
        drawChip(text, COLOR_GREEN, 1);
    }

    ImGui::EndChild();
}

void UI::drawPianoBox(const std::unordered_set<int>& pressedKeys, ImVec2 size) {
    using namespace PianoLayout;

    beginCard("PianoBox", size, "KEYBOARD   C4 to B5");

    ImDrawList* drawList = ImGui::GetWindowDrawList();

    // The legend (what each dot color means) sits on the title line when
    // there is room, so the keys can be taller. If not, it goes under the piano.
    ImVec2 windowPos = ImGui::GetWindowPos();
    float windowWidth = ImGui::GetWindowWidth();
    float legendWidth = 0.0f;
    for (const CT::ChordType& type : CT::chordTypes()) {
        legendWidth += 18.0f + ImGui::CalcTextSize(type.name.c_str()).x + 22.0f;
    }
    legendWidth += 20.0f + ImGui::CalcTextSize("Highlighted chord").x;
    bool legendInHeader = (mode == Mode::Learner) && (windowWidth > legendWidth + 620.0f);

    // Make the piano as big as the box allows. The sizes in pianoLayout.hpp
    // are for scale 1. "scale" is used sideways and "scaleY" up and down, so
    // everything drawn is multiplied by them and mouse positions are divided.
    // Some room is kept under the piano for the legend and a caption.
    ImVec2 available = ImGui::GetContentRegionAvail();
    float pianoWidth = WHITE_KEY_COUNT * WHITE_KEY_WIDTH;
    float reserved = legendInHeader ? 16.0f : 64.0f;
    float scale = std::max(0.3f, (available.x - 24.0f) / pianoWidth);
    float scaleY = std::max(0.3f, (available.y - reserved) / WHITE_KEY_HEIGHT);
    // Keep the keys a pleasant shape: never more than 1.7 times wider, or
    // 1.8 times taller, than the normal proportions.
    scale = std::min(scale, scaleY * 1.7f);
    scaleY = std::min(scaleY, scale * 1.8f);

    // Legend on the title line, at the right edge of the card.
    if (legendInHeader) {
        float legendX = windowPos.x + windowWidth - legendWidth - ImGui::GetStyle().WindowPadding.x;
        float legendTop = windowPos.y + ImGui::GetStyle().WindowPadding.y;
        for (int type = 0; type < static_cast<int>(CT::chordTypes().size()); type++) {
            const std::string& name = CT::chordTypes()[type].name;
            drawList->AddCircleFilled(ImVec2(legendX + 6.0f, legendTop + 8.0f), 6.0f, typeColor(type));
            drawList->AddText(ImVec2(legendX + 18.0f, legendTop - 1.0f), COLOR_TEXT, name.c_str());
            legendX += 18.0f + ImGui::CalcTextSize(name.c_str()).x + 22.0f;
        }
        drawList->AddRectFilled(ImVec2(legendX, legendTop + 2.0f), ImVec2(legendX + 13.0f, legendTop + 15.0f),
                                KEY_WHITE_GLOW, 3.0f);
        drawList->AddRect(ImVec2(legendX, legendTop + 2.0f), ImVec2(legendX + 13.0f, legendTop + 15.0f),
                          COLOR_GOLD, 3.0f, 0, 1.5f);
        drawList->AddText(ImVec2(legendX + 20.0f, legendTop - 1.0f), COLOR_TEXT, "Highlighted chord");
    }

    // Center the piano inside the box.
    float offsetX = std::max(12.0f, (available.x - pianoWidth * scale) * 0.5f);
    ImVec2 cursor = ImGui::GetCursorScreenPos();
    ImVec2 origin(cursor.x + offsetX, cursor.y + 8.0f);

    float whiteWidth = (WHITE_KEY_WIDTH - 2.0f) * scale;
    float whiteHeight = WHITE_KEY_HEIGHT * scaleY;

    // Mouse: a normal click holds the key while the button is down. Shift +
    // click latches a key (and Shift + click again lets go), so a whole chord
    // can be played with the mouse. The key under the mouse is found with
    // noteAtPoint() from pianoLayout.hpp.
    int noteUnderMouse = -1;
    if (ImGui::IsWindowHovered()) {
        ImVec2 mouse = ImGui::GetMousePos();
        noteUnderMouse = noteAtPoint((mouse.x - origin.x) / scale, (mouse.y - origin.y) / scaleY);
    }
    input.updateMouse(noteUnderMouse, ImGui::IsMouseDown(ImGuiMouseButton_Left),
                      ImGui::IsMouseClicked(ImGuiMouseButton_Left), ImGui::GetIO().KeyShift);

    // A key is lit if the MIDI keyboard, the mouse or the computer keyboard
    // is holding it.
    std::vector<int> litNotes = keysToHighlight(pressedKeys);
    auto isLit = [&](int note) {
        return std::find(litNotes.begin(), litNotes.end(), note) != litNotes.end();
    };
    auto isGlowing = [&](int note) {
        return std::find(glowNotes.begin(), glowNotes.end(), note) != glowNotes.end();
    };

    // Colored dots: which keys could finish a chord. They are shown while a
    // chord is still being built (not once it is complete).
    std::map<int, std::vector<ImU32>> dots;
    if (mode == Mode::Learner && showDots && !pressedKeys.empty() && !session.currentChord.found) {
        int lowest = CT::lowestNote(pressedKeys);
        int lowestPc = CT::pitchClass(lowest);
        for (const CT::Candidate& c : CT::possibleChords(pressedKeys)) {
            if (!c.possible) {
                continue;
            }
            for (int pc : c.missingPcs) {
                int note = lowest + ((pc - lowestPc) % 12 + 12) % 12;
                if (isInRange(note)) {
                    dots[note].push_back(typeColor(c.typeIndex));
                }
            }
        }
    }

    // The dark case behind the keys.
    drawList->AddRectFilled(add(origin, -10.0f, -8.0f),
                            add(origin, pianoWidth * scale + 8.0f, whiteHeight + 8.0f),
                            PIANO_CASE, 10.0f);

    float labelSize = ImGui::GetFontSize() * 0.82f;
    ImFont* font = ImGui::GetFont();

    // White keys first, then black keys on top of them.
    for (int note = FIRST_NOTE; note <= LAST_NOTE; note++) {
        if (isBlackKey(note)) {
            continue;
        }
        float x = origin.x + keyX(note) * scale;
        ImVec2 topLeft(x, origin.y);
        ImVec2 bottomRight(x + whiteWidth, origin.y + whiteHeight);

        ImU32 fill = KEY_WHITE;
        ImU32 shade = KEY_WHITE_SHADE;
        if (isLit(note)) {
            fill = KEY_WHITE_PRESSED;
            shade = KEY_WHITE_PRESSED_SHADE;
        } else if (isGlowing(note)) {
            fill = KEY_WHITE_GLOW;
            shade = KEY_WHITE_GLOW_SHADE;
        }
        drawList->AddRectFilled(topLeft, bottomRight, fill, 5.0f, ImDrawFlags_RoundCornersBottom);
        // A darker band along the bottom gives the key some depth.
        drawList->AddRectFilled(ImVec2(x, bottomRight.y - 9.0f * scale), bottomRight, shade, 5.0f,
                                ImDrawFlags_RoundCornersBottom);
        if (isGlowing(note) && !isLit(note)) {
            drawList->AddRect(topLeft, bottomRight, COLOR_GOLD, 5.0f, ImDrawFlags_RoundCornersBottom, 2.5f);
        } else {
            drawList->AddRect(topLeft, bottomRight, KEY_EDGE, 5.0f, ImDrawFlags_RoundCornersBottom, 1.0f);
        }

        // Labels: the note name on the C keys (where each octave starts) and
        // the computer key that plays this note.
        float labelY = bottomRight.y - 12.0f * scale - labelSize;
        const char* letter = computerKeyLetter(note - input.octaveShift);
        if (letter[0] != '\0') {
            float w = textWidth(labelSize, letter);
            drawList->AddText(font, labelSize, ImVec2(x + (whiteWidth - w) * 0.5f, labelY),
                              KEY_LABEL, letter);
            labelY -= labelSize + 4.0f;
        }
        // Note name: every key when "Note names" is on, otherwise only the C keys.
        if (showNoteNames || note % 12 == 0) {
            std::string name = noteName(note);
            float w = textWidth(labelSize, name.c_str());
            drawList->AddText(font, labelSize, ImVec2(x + (whiteWidth - w) * 0.5f, labelY),
                              note % 12 == 0 ? COLOR_ACCENT : COLOR_MUTED, name.c_str());
        }
    }

    for (int note = FIRST_NOTE; note <= LAST_NOTE; note++) {
        if (!isBlackKey(note)) {
            continue;
        }
        float x = origin.x + keyX(note) * scale;
        float width = BLACK_KEY_WIDTH * scale;
        float height = BLACK_KEY_HEIGHT * scaleY;
        ImVec2 topLeft(x, origin.y);
        ImVec2 bottomRight(x + width, origin.y + height);

        ImU32 fill = KEY_BLACK;
        if (isLit(note)) {
            fill = KEY_BLACK_PRESSED;
        } else if (isGlowing(note)) {
            fill = KEY_BLACK_GLOW;
        }
        drawList->AddRectFilled(topLeft, bottomRight, fill, 4.0f, ImDrawFlags_RoundCornersBottom);
        // A lighter strip at the bottom, like the shine on a real black key.
        if (!isLit(note) && !isGlowing(note)) {
            drawList->AddRectFilled(ImVec2(x + 3.0f, bottomRight.y - 10.0f * scale),
                                    ImVec2(bottomRight.x - 3.0f, bottomRight.y - 3.0f),
                                    KEY_BLACK_SHINE, 3.0f);
        }
        if (isGlowing(note) && !isLit(note)) {
            drawList->AddRect(topLeft, bottomRight, COLOR_GOLD, 4.0f, ImDrawFlags_RoundCornersBottom, 2.5f);
        }

        float blackLabelY = bottomRight.y - 10.0f * scale - labelSize * 0.5f - 2.0f;
        const char* letter = computerKeyLetter(note - input.octaveShift);
        if (letter[0] != '\0') {
            float w = textWidth(labelSize, letter);
            drawList->AddText(font, labelSize, ImVec2(x + (width - w) * 0.5f, blackLabelY),
                              IM_COL32(190, 196, 212, 255), letter);
        }
        blackLabelY -= labelSize + 3.0f;  // note name always sits on the same line
        if (showNoteNames) {
            std::string name = noteName(note);  // e.g. C#4, shown as C#
            while (!name.empty() && std::isdigit(static_cast<unsigned char>(name.back()))) {
                name.pop_back();
            }
            float w = textWidth(labelSize, name.c_str());
            drawList->AddText(font, labelSize, ImVec2(x + (width - w) * 0.5f, blackLabelY),
                              IM_COL32(150, 160, 185, 255), name.c_str());
        }
    }

    // Draw the dots last so they sit on top of the keys.
    for (const auto& entry : dots) {
        int note = entry.first;
        const std::vector<ImU32>& colors = entry.second;
        float centerX = 0.0f;
        float centerY = 0.0f;
        if (isBlackKey(note)) {
            centerX = origin.x + keyX(note) * scale + BLACK_KEY_WIDTH * scale * 0.5f;
            centerY = origin.y + BLACK_KEY_HEIGHT * scaleY * 0.40f;
        } else {
            centerX = origin.x + keyX(note) * scale + whiteWidth * 0.5f;
            centerY = origin.y + whiteHeight * 0.72f;  // below the black keys
        }
        // Two dots must fit side by side on one key, so the size follows the key width.
        float keyWidth = (isBlackKey(note) ? BLACK_KEY_WIDTH : WHITE_KEY_WIDTH - 2.0f) * scale;
        float step = std::min(17.0f, keyWidth * 0.44f);
        float radius = std::max(3.5f, std::min(7.5f, step * 0.46f));
        float first = -step * (static_cast<float>(colors.size()) - 1.0f) * 0.5f;
        for (size_t i = 0; i < colors.size(); i++) {
            ImVec2 center(centerX + first + step * static_cast<float>(i), centerY);
            drawList->AddCircleFilled(center, radius, colors[i]);
            drawList->AddCircle(center, radius, IM_COL32(255, 255, 255, 230), 0, 1.6f);
        }
    }

    // Legend under the piano: one clean row (it goes on to a second row if
    // the window is narrow).
    float legendY = origin.y + whiteHeight + 16.0f;
    float rightLimit = cursor.x + available.x;
    if (mode == Mode::Learner) {
        float captionY = legendY - 2.0f;
        if (legendInHeader) {
            // The caption goes on the title line, between the title and the legend.
            float captionTop = windowPos.y + ImGui::GetStyle().WindowPadding.y - 1.0f;
            float captionX = windowPos.x + 230.0f;
            if (!glowCaption.empty()) {
                drawList->AddText(ImVec2(captionX, captionTop), COLOR_GOLD, glowCaption.c_str());
            } else {
                drawList->AddText(ImVec2(captionX, captionTop), COLOR_MUTED,
                                  "Dots show which keys could finish a chord.");
            }
        } else {
            float legendX = origin.x;
            auto startItem = [&](float itemWidth) {
                if (legendX + itemWidth > rightLimit && legendX > origin.x) {
                    legendX = origin.x;
                    legendY += 22.0f;
                }
            };
            for (int type = 0; type < static_cast<int>(CT::chordTypes().size()); type++) {
                const std::string& name = CT::chordTypes()[type].name;
                float itemWidth = 18.0f + ImGui::CalcTextSize(name.c_str()).x;
                startItem(itemWidth);
                drawList->AddCircleFilled(ImVec2(legendX + 6.0f, legendY + 8.0f), 6.0f, typeColor(type));
                drawList->AddText(ImVec2(legendX + 18.0f, legendY - 1.0f), COLOR_TEXT, name.c_str());
                legendX += itemWidth + 22.0f;
            }
            float itemWidth = 20.0f + ImGui::CalcTextSize("Highlighted chord").x;
            startItem(itemWidth);
            drawList->AddRectFilled(ImVec2(legendX, legendY + 2.0f), ImVec2(legendX + 13.0f, legendY + 15.0f),
                                    KEY_WHITE_GLOW, 3.0f);
            drawList->AddRect(ImVec2(legendX, legendY + 2.0f), ImVec2(legendX + 13.0f, legendY + 15.0f),
                              COLOR_GOLD, 3.0f, 0, 1.5f);
            drawList->AddText(ImVec2(legendX + 20.0f, legendY - 1.0f), COLOR_TEXT, "Highlighted chord");
            captionY = legendY + 24.0f;
        }

        if (!legendInHeader) {
            if (!glowCaption.empty()) {
                drawList->AddText(ImVec2(origin.x, captionY), COLOR_GOLD, glowCaption.c_str());
            } else if (!narrow) {
                drawList->AddText(ImVec2(origin.x, captionY), COLOR_MUTED,
                                  "Dots show which keys could finish a chord.");
            }
        }
    } else {
        drawList->AddText(ImVec2(origin.x, legendY - 1.0f), COLOR_MUTED,
                          narrow ? "Click to play. Shift + click holds a key."
                                 : "Click to play a key. Shift + click holds it (for chords), Shift + click again lets go. Z / X change the octave.");
    }

    ImGui::EndChild();
}

void UI::drawChordHelperBox(const std::unordered_set<int>& pressedKeys, ImVec2 size) {
    beginCard("HelperBox", size, "CHORD HELPER");

    // Dropdowns: choose a chord type and an inversion to see it on the piano.
    const char* typeItems[] = { "None", "Major", "Minor", "Diminished", "Augmented" };
    int typeChoice = session.highlightType + 1;
    ImGui::SetNextItemWidth(160.0f);
    if (ImGui::Combo("Highlight chord", &typeChoice, typeItems, 5)) {
        session.highlightType = typeChoice - 1;
        session.highlightRootPc = -1;
        session.practiceMsg.clear();
    }

    const char* inversionItems[] = { "Root position", "1st inversion", "2nd inversion" };
    ImGui::SetNextItemWidth(160.0f);
    ImGui::Combo("Inversion", &session.highlightInversion, inversionItems, 3);

    ImGui::Spacing();
    subTitle("POSSIBLE CHORDS FROM THE PRESSED NOTE");
    ImGui::Separator();
    ImGui::Spacing();

    if (pressedKeys.empty()) {
        subTitle("Press a key to see what it could become.");
    } else if (session.currentChord.found) {
        ImGui::TextWrapped("Chord complete: %s",
                           CT::chordName(session.currentChord.rootPc, session.currentChord.typeIndex).c_str());
    } else {
        int rootPc = CT::pitchClass(CT::lowestNote(pressedKeys));
        std::set<int> pressedPcs;
        for (int note : pressedKeys) {
            pressedPcs.insert(CT::pitchClass(note));
        }

        ImDrawList* drawList = ImGui::GetWindowDrawList();
        for (const CT::Candidate& c : CT::possibleChords(pressedKeys)) {
            ImVec2 p = ImGui::GetCursorScreenPos();
            drawList->AddCircleFilled(ImVec2(p.x + 7.0f, p.y + ImGui::GetTextLineHeight() * 0.5f),
                                      6.0f, c.possible ? typeColor(c.typeIndex)
                                                       : IM_COL32(70, 75, 90, 255));
            ImGui::Dummy(ImVec2(20.0f, ImGui::GetTextLineHeight()));
            ImGui::SameLine();

            std::string name = CT::chordName(rootPc, c.typeIndex);
            if (c.possible) {
                std::string need;
                for (int pc : c.missingPcs) {
                    need += (need.empty() ? "" : " + ") + CT::pitchClassName(pc);
                }
                ImGui::TextWrapped("%s: add %s", name.c_str(), need.c_str());
            } else {
                // Which pressed note does not belong to this chord?
                std::vector<int> chordPcs = CT::chordPitchClasses(rootPc, c.typeIndex);
                std::string wrong;
                for (int pc : pressedPcs) {
                    if (std::find(chordPcs.begin(), chordPcs.end(), pc) == chordPcs.end()) {
                        wrong += (wrong.empty() ? "" : ", ") + CT::pitchClassName(pc);
                    }
                }
                ImGui::PushStyleColor(ImGuiCol_Text, vec4(COLOR_MUTED));
                ImGui::TextWrapped("%s: ruled out (no %s)", name.c_str(), wrong.c_str());
                ImGui::PopStyleColor();
            }
        }
    }

    ImGui::EndChild();
}

void UI::drawSuggestionBox(ImVec2 size) {
    beginCard("SuggestionBox", size, "IDEAS FOR WHAT COMES NEXT");

    ImVec4 amber = vec4(COLOR_AMBER);

    // A friendly reply to the chord that was just played.
    if (!session.feedback.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, vec4(COLOR_GREEN));
        ImGui::TextWrapped("%s", session.feedback.c_str());
        ImGui::PopStyleColor();
    }

    if (!session.suggestionsVisible) {
        subTitleWrapped(autoSuggest ? "Play whatever you like, nothing here is a rule. Ideas appear if you pause."
                                    : "Play whatever you like, nothing here is a rule.");
        if (ImGui::Button("Show ideas now")) {
            session.suggestRequested = true;
        }
    } else {
        if (session.history.empty()) {
            ImGui::PushStyleColor(ImGuiCol_Text, amber);
            ImGui::TextWrapped("%s", session.hasPlayed ? "Those notes are not a full chord yet. Any three different notes work, or try:"
                                               : "Not sure how to start? Any chord is fine. Some friendly ones:");
            ImGui::PopStyleColor();
        } else {
            ImGui::PushStyleColor(ImGuiCol_Text, amber);
            ImGui::TextWrapped("Some ideas in %s major (you can play anything):",
                               CT::pitchClassName(session.ideasKeyPc).c_str());
            ImGui::PopStyleColor();
        }
        ImDrawList* drawList = ImGui::GetWindowDrawList();

        for (size_t i = 0; i < session.suggestions.size(); i++) {
            const CT::Suggestion& s = session.suggestions[i];
            ImVec2 p = ImGui::GetCursorScreenPos();
            drawList->AddCircleFilled(ImVec2(p.x + 8.0f, p.y + ImGui::GetTextLineHeight() * 0.5f + 2.0f),
                                      6.0f, typeColor(s.typeIndex));
            ImGui::Dummy(ImVec2(22.0f, ImGui::GetTextLineHeight() + 4.0f));
            ImGui::SameLine();

            std::string label = std::to_string(i + 1) + ".  " + CT::chordName(s.rootPc, s.typeIndex) +
                                ": " + s.reason;
            bool selected = (static_cast<int>(i) == session.selectedSuggestion) ||
                            (session.selectedSuggestion < 0 && i == 0);
            if (ImGui::Selectable(label.c_str(), selected)) {
                session.selectedSuggestion = static_cast<int>(i);
                session.clearPractice();  // clicking an idea shows that idea on the piano
            }
        }

        if (!session.bridgeText.empty()) {
            ImGui::TextColored(amber, "Bridge:");
            ImGui::SameLine();
            ImGui::TextWrapped("%s", session.bridgeText.c_str());
        }
        subTitle("Click an idea to see it on the piano.");
        ImGui::SameLine();
        if (ImGui::SmallButton("Hide ideas")) {
            session.suggestionsVisible = false;
            session.suggestRequested = false;
            session.selectedSuggestion = -1;
            session.lastChangeTime = ImGui::GetTime();  // wait a full pause before showing ideas again
        }
    }

    ImGui::EndChild();
}

void UI::drawInversionBox(ImVec2 size) {
    beginCard("InversionBox", size, "WHAT IS AN INVERSION?");

    if (!session.practiceMsg.empty()) {
        // A friendly reply replaces the intro text while it is showing.
        ImVec4 col = session.practiceMood == 1 ? vec4(COLOR_GREEN)
                   : session.practiceMood == 2 ? vec4(COLOR_AMBER) : vec4(COLOR_ACCENT);
        ImGui::PushStyleColor(ImGuiCol_Text, col);
        ImGui::TextWrapped("%s", session.practiceMsg.c_str());
        ImGui::PopStyleColor();
    } else {
        ImGui::TextWrapped("The same chord can have a different note at the bottom. "
                           "The notes stay the same, only the order changes.");
    }
    ImGui::Spacing();

    // Pick any chord to see its inversions. "Auto" follows what is being
    // played (or C Major at the start).
    const char* rootItems[] = { "Auto", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const char* typeItems[] = { "Major", "Minor", "Diminished", "Augmented" };
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(vec4(COLOR_ACCENT), "Example chord:");
    ImGui::SameLine();
    int rootChoice = exampleRootPc + 1;
    ImGui::SetNextItemWidth(84.0f);
    if (ImGui::Combo("##exampleRoot", &rootChoice, rootItems, 13)) {
        exampleRootPc = rootChoice - 1;
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(exampleRootPc < 0);
    ImGui::SetNextItemWidth(130.0f);
    ImGui::Combo("##exampleType", &exampleType, typeItems, 4);
    ImGui::EndDisabled();

    CT::PlayedChord base{ 0, CT::MAJOR };
    if (exampleRootPc >= 0) {
        base = CT::PlayedChord{ exampleRootPc, exampleType };
    } else if (session.currentChord.found) {
        base = CT::PlayedChord{ session.currentChord.rootPc, session.currentChord.typeIndex };
    } else if (!session.history.empty()) {
        base = session.history.back();
    }
    ImGui::TextColored(vec4(COLOR_ACCENT), "%s", CT::chordName(base.rootPc, base.typeIndex).c_str());
    if (session.highlightType >= 0) {
        ImGui::SameLine();
        if (ImGui::SmallButton("Clear glow")) {
            session.clearPractice();
        }
    }

    for (int inversion = 0; inversion < 3; inversion++) {
        ImGui::PushID(inversion);

        std::vector<int> notes = CT::chordNotes(base.rootPc, base.typeIndex, inversion);
        bool isPlaying = session.currentChord.found && session.currentChord.inversion == inversion &&
                         session.currentChord.rootPc == base.rootPc &&
                         session.currentChord.typeIndex == base.typeIndex;

        std::string name = CT::inversionName(inversion);
        name[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(name[0])));
        std::string line = name + ":  " + noteNames(notes);
        if (isPlaying) {
            ImGui::TextColored(vec4(COLOR_ACCENT), "%s  <- playing", line.c_str());
        } else {
            ImGui::TextUnformatted(line.c_str());
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("Show")) {
            session.startPractice(base.rootPc, base.typeIndex, inversion, ImGui::GetTime());
            // Keep this chord in the box, even after other chords are played.
            exampleRootPc = base.rootPc;
            exampleType = base.typeIndex;
        }

        ImGui::PopID();
    }

    ImGui::EndChild();
}