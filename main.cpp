#include "header.h"
#include <SDL.h>

/*
NOTE : You are free to change the code as you wish, the main objective is to make the
       application work and pass the audit.

       It will be provided the main function with the following functions :

       - `void systemWindow(const char *id, ImVec2 size, ImVec2 position)`
            This function will draw the system window on your screen
       - `void memoryProcessesWindow(const char *id, ImVec2 size, ImVec2 position)`
            This function will draw the memory and processes window on your screen
       - `void networkWindow(const char *id, ImVec2 size, ImVec2 position)`
            This function will draw the network window on your screen
*/

// About Desktop OpenGL function loaders:
//  Modern desktop OpenGL doesn't have a standard portable header file to load OpenGL function pointers.
//  Helper libraries are often used for this purpose! Here we are supporting a few common ones (gl3w, glew, glad).
//  You may use another loader/header of your choice (glext, glLoadGen, etc.), or chose to manually implement your own.
#if defined(IMGUI_IMPL_OPENGL_LOADER_GL3W)
#include <GL/gl3w.h> // Initialize with gl3wInit()
#elif defined(IMGUI_IMPL_OPENGL_LOADER_GLEW)
#include <GL/glew.h> // Initialize with glewInit()
#elif defined(IMGUI_IMPL_OPENGL_LOADER_GLAD)
#include <glad/glad.h> // Initialize with gladLoadGL()
#elif defined(IMGUI_IMPL_OPENGL_LOADER_GLAD2)
#include <glad/gl.h> // Initialize with gladLoadGL(...) or gladLoaderLoadGL()
#elif defined(IMGUI_IMPL_OPENGL_LOADER_GLBINDING2)
#define GLFW_INCLUDE_NONE      // GLFW including OpenGL headers causes ambiguity or multiple definition errors.
#include <glbinding/Binding.h> // Initialize with glbinding::Binding::initialize()
#include <glbinding/gl/gl.h>
using namespace gl;
#elif defined(IMGUI_IMPL_OPENGL_LOADER_GLBINDING3)
#define GLFW_INCLUDE_NONE        // GLFW including OpenGL headers causes ambiguity or multiple definition errors.
#include <glbinding/glbinding.h> // Initialize with glbinding::initialize()
#include <glbinding/gl/gl.h>
using namespace gl;
#else
#include IMGUI_IMPL_OPENGL_LOADER_CUSTOM
#endif

// ---------------------------------------------------------------------------
// Shared helpers
// ---------------------------------------------------------------------------

// Returns true once every `interval` seconds for the given timer.
static bool every(double &last, double interval)
{
    double now = ImGui::GetTime();
    if (now - last >= interval)
    {
        last = now;
        return true;
    }
    return false;
}

// A scrolling performance graph with its own controls:
// pause checkbox, FPS slider (samples per second) and Y scale slider.
struct Graph
{
    static const int SIZE = 120;
    float values[SIZE];
    int offset;
    bool paused;
    float fps;
    float yMax;
    float yMin;
    float yLimit;
    double lastTick;

    Graph(float yDefault, float yLow, float yHigh)
        : offset(0), paused(false), fps(10.0f), yMax(yDefault), yMin(yLow), yLimit(yHigh), lastTick(0.0)
    {
        for (int i = 0; i < SIZE; i++)
            values[i] = 0.0f;
    }

    // True when the graph should take a new sample this frame.
    bool tick()
    {
        if (paused)
            return false;
        return every(lastTick, 1.0 / fps);
    }

    void push(float v)
    {
        values[offset] = v;
        offset = (offset + 1) % SIZE;
    }

    void draw(const char *id, const char *overlay)
    {
        ImGui::PushID(id);
        ImGui::Checkbox("Pause animation", &paused);
        ImGui::SliderFloat("FPS", &fps, 1.0f, 60.0f, "%.0f");
        ImGui::SliderFloat("Y scale", &yMax, yMin, yLimit, "%.0f");
        float height = ImGui::GetContentRegionAvail().y;
        if (height < 80.0f)
            height = 80.0f;
        ImGui::PlotLines("##graph", values, SIZE, offset, overlay, 0.0f, yMax,
                         ImVec2(ImGui::GetContentRegionAvail().x, height));
        ImGui::PopID();
    }
};

// How a size is printed, so it reads the same as the command the auditor
// compares it with.
enum SizeStyle
{
    STYLE_FREE,    // Linux `free -h`: 3.8Gi
    STYLE_DF,      // Linux `df -h`: 98G (rounded up)
    STYLE_DF_MAC,  // macOS `df -h`: 460Gi
    STYLE_TOP_MAC, // macOS `top` PhysMem: 15G, 2510M
    STYLE_SYSCTL   // macOS `sysctl vm.swapusage`: 6188.06M
};

static string formatSize(unsigned long long bytes, SizeStyle style)
{
    switch (style)
    {
    case STYLE_DF:
        return formatBytes(bytes, true, "");
    case STYLE_TOP_MAC:
        return formatTopBytes(bytes);
    case STYLE_SYSCTL:
    {
        char buf[32];
        snprintf(buf, sizeof(buf), "%.2fM", (double)bytes / (1024.0 * 1024.0));
        return buf;
    }
    default:
        return formatBytes(bytes, false, "i");
    }
}

// Progress bar with a caption and "used / total" on top of it.
static void usageBar(const char *label, unsigned long long used, unsigned long long total, SizeStyle style)
{
    float fraction = total > 0 ? (float)((double)used / (double)total) : 0.0f;
    char overlay[96];
    snprintf(overlay, sizeof(overlay), "%s / %s (%.1f%%)", formatSize(used, style).c_str(),
             formatSize(total, style).c_str(), fraction * 100.0f);
    ImGui::Text("%s", label);
    ImGui::ProgressBar(fraction, ImVec2(-1, 0), overlay);
}

// ---------------------------------------------------------------------------
// System window
// ---------------------------------------------------------------------------

// systemWindow, display information for the system monitorization
void systemWindow(const char *id, ImVec2 size, ImVec2 position)
{
    ImGui::Begin(id);
    ImGui::SetWindowSize(id, size);
    ImGui::SetWindowPos(id, position);

    static const string user = getUserName();
    static const string host = getHostName();
    static const string cpuName = CPUinfo();
    static TaskCounts tasks = getTaskCounts();
    static double tasksTimer = 0.0;
    if (every(tasksTimer, 1.0))
        tasks = getTaskCounts();

    ImGui::Text("Operating system: %s", getOsName());
    ImGui::Text("User: %s", user.c_str());
    ImGui::Text("Hostname: %s", host.c_str());
    ImGui::Text("Tasks: %d total, %d running, %d sleeping, %d uninterruptible,",
                tasks.total, tasks.running, tasks.sleeping, tasks.uninterruptible);
    ImGui::Text("       %d zombie, %d traced/stopped, %d interrupted (idle)",
                tasks.zombie, tasks.stopped, tasks.idle);
    ImGui::Text("CPU: %s", cpuName.c_str());
    ImGui::Separator();

    // Graphs keep sampling even when their tab is hidden.
    static Graph cpuGraph(100.0f, 10.0f, 200.0f);
    static Graph fanGraph(5000.0f, 100.0f, 10000.0f);
    static Graph tempGraph(100.0f, 10.0f, 150.0f);
    static CPUStats prevCpu = readCPUStats();
    static double prevCpuTime = ImGui::GetTime();
    static float cpuNow = 0.0f;
    static FanInfo fan = readFan();
    static float tempNow = 0.0f;
    static bool hasTemp = readTemperature(tempNow);

    if (cpuGraph.tick())
    {
        // CPU counters move in coarse steps (macOS updates them only a few
        // times a second), so measure over at least half a second and repeat
        // the last value in between instead of dropping to 0.
        double now = ImGui::GetTime();
        if (now - prevCpuTime >= 0.5)
        {
            CPUStats cur = readCPUStats();
            cpuNow = cpuPercent(prevCpu, cur);
            prevCpu = cur;
            prevCpuTime = now;
        }
        cpuGraph.push(cpuNow);
    }
    if (fanGraph.tick())
    {
        fan = readFan();
        fanGraph.push((float)fan.speed);
    }
    if (tempGraph.tick())
    {
        hasTemp = readTemperature(tempNow);
        tempGraph.push(tempNow);
    }

    char overlay[64];
    if (ImGui::BeginTabBar("SystemTabs"))
    {
        if (ImGui::BeginTabItem("CPU"))
        {
            snprintf(overlay, sizeof(overlay), "CPU %.1f%%", cpuNow);
            cpuGraph.draw("cpu", overlay);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Fan"))
        {
            if (fan.available)
            {
                ImGui::Text("Status: %s", fan.status.c_str());
                ImGui::Text("Speed: %d RPM", fan.speed);
                ImGui::Text("Level: %s", fan.level.c_str());
            }
            else
                ImGui::TextDisabled("No fan sensor found");
            snprintf(overlay, sizeof(overlay), "%d RPM", fan.speed);
            fanGraph.draw("fan", overlay);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Thermal"))
        {
            if (hasTemp)
                snprintf(overlay, sizeof(overlay), "Temperature %.1f C", tempNow);
            else
                snprintf(overlay, sizeof(overlay), "No temperature sensor found");
            tempGraph.draw("thermal", overlay);
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }

    ImGui::End();
}

// ---------------------------------------------------------------------------
// Memory and processes window
// ---------------------------------------------------------------------------

// Process rows with CPU usage computed from the change in CPU time since the
// previous refresh, like `top` (100% = one full core).
static vector<ProcRow> refreshProcesses(const MemInfo &mem)
{
    static map<int, double> prevCpu;
    static double prevTime = 0.0;

    double now = ImGui::GetTime();
    double elapsed = now - prevTime;
    vector<Proc> procs = readProcesses();
    map<int, double> cpu;
    vector<ProcRow> rows;
    rows.reserve(procs.size());

    for (const Proc &p : procs)
    {
        ProcRow row;
        row.pid = p.pid;
        row.name = p.name;
        row.state = p.state;
        row.hasUsage = p.hasUsage;
        row.cpu = 0.0f;
        row.mem = 0.0f;
        row.memBytes = p.rss;
        if (p.hasUsage)
        {
            cpu[p.pid] = p.cpuSeconds;
            auto it = prevCpu.find(p.pid);
            if (it != prevCpu.end() && prevTime > 0.0 && elapsed > 0.0)
                row.cpu = (float)(100.0 * (p.cpuSeconds - it->second) / elapsed);
            if (mem.ramTotal > 0)
                row.mem = (float)(100.0 * (double)p.rss / (double)mem.ramTotal);
        }
        rows.push_back(row);
    }
    prevCpu.swap(cpu);
    prevTime = now;
    return rows;
}

// memoryProcessesWindow, display information for the memory and processes information
void memoryProcessesWindow(const char *id, ImVec2 size, ImVec2 position)
{
    ImGui::Begin(id);
    ImGui::SetWindowSize(id, size);
    ImGui::SetWindowPos(id, position);

    static MemInfo mem = readMemInfo();
    static DiskInfo disk = readDiskInfo("/");
    static vector<ProcRow> rows = refreshProcesses(mem);
    static double timer = 0.0;
    if (every(timer, 1.0))
    {
        mem = readMemInfo();
        disk = readDiskInfo("/");
        rows = refreshProcesses(mem);
    }

#ifdef __APPLE__
    usageBar("Physical Memory (RAM)", mem.ramUsed, mem.ramTotal, STYLE_TOP_MAC);
    usageBar("Virtual Memory (SWAP)", mem.swapUsed, mem.swapTotal, STYLE_SYSCTL);
    usageBar("Disk (/)", disk.used, disk.total, STYLE_DF_MAC);
#else
    usageBar("Physical Memory (RAM)", mem.ramUsed, mem.ramTotal, STYLE_FREE);
    usageBar("Virtual Memory (SWAP)", mem.swapUsed, mem.swapTotal, STYLE_FREE);
    usageBar("Disk (/)", disk.used, disk.total, STYLE_DF);
#endif
    ImGui::Separator();

    static set<int> selected;
    static ImGuiTextFilter filter;

    if (ImGui::BeginTabBar("MemoryTabs"))
    {
        if (ImGui::BeginTabItem("Processes"))
        {
            filter.Draw("Filter", 200.0f);
            ImGui::SameLine();
            ImGui::Text("%d selected", (int)selected.size());
            ImGui::SameLine();
            if (ImGui::SmallButton("Clear"))
                selected.clear();

            ImGuiTableFlags flags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
                                    ImGuiTableFlags_ScrollY | ImGuiTableFlags_Resizable;
            if (ImGui::BeginTable("ProcessTable", 5, flags, ImVec2(0, ImGui::GetContentRegionAvail().y)))
            {
                ImGui::TableSetupScrollFreeze(0, 1);
                ImGui::TableSetupColumn("PID");
                ImGui::TableSetupColumn("Name");
                ImGui::TableSetupColumn("State");
                ImGui::TableSetupColumn("CPU usage");
                ImGui::TableSetupColumn("Memory usage");
                ImGui::TableHeadersRow();

                char pidText[16];
                for (const ProcRow &row : rows)
                {
                    snprintf(pidText, sizeof(pidText), "%d", row.pid);
                    if (!filter.PassFilter(row.name.c_str()) && !filter.PassFilter(pidText))
                        continue;

                    ImGui::TableNextRow();
                    ImGui::TableNextColumn();
                    bool isSelected = selected.count(row.pid) > 0;
                    // A click toggles the row, so several rows can be selected.
                    if (ImGui::Selectable(pidText, isSelected, ImGuiSelectableFlags_SpanAllColumns))
                    {
                        if (isSelected)
                            selected.erase(row.pid);
                        else
                            selected.insert(row.pid);
                    }
                    ImGui::TableNextColumn();
                    ImGui::TextUnformatted(row.name.c_str());
                    ImGui::TableNextColumn();
                    ImGui::Text("%c", row.state);
                    ImGui::TableNextColumn();
                    if (row.hasUsage)
                        ImGui::Text("%.1f%%", row.cpu);
                    else
                        ImGui::TextDisabled("-");
                    ImGui::TableNextColumn();
                    if (row.hasUsage)
                        ImGui::Text("%.1f%% (%s)", row.mem, formatBytes(row.memBytes, false, "").c_str());
                    else
                        ImGui::TextDisabled("-");
                }
                ImGui::EndTable();
            }
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }

    ImGui::End();
}

// ---------------------------------------------------------------------------
// Network window
// ---------------------------------------------------------------------------

// Bar from 0 GB to 2 GB with the value in the best unit on top.
static void networkBar(const string &name, unsigned long long bytes)
{
    const double maxBytes = 2.0 * 1024.0 * 1024.0 * 1024.0;
    float fraction = (float)((double)bytes / maxBytes);
    if (fraction > 1.0f)
        fraction = 1.0f;
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(name.c_str());
    ImGui::SameLine(110);
    ImGui::ProgressBar(fraction, ImVec2(-1, 0), formatNetBytes(bytes).c_str());
}

// network, display information network information
void networkWindow(const char *id, ImVec2 size, ImVec2 position)
{
    ImGui::Begin(id);
    ImGui::SetWindowSize(id, size);
    ImGui::SetWindowPos(id, position);

    static Networks nets = readIP4s();
    static vector<NetDev> devs = readNetDevs();
    static double timer = 0.0;
    if (every(timer, 1.0))
    {
        nets = readIP4s();
        devs = readNetDevs();
    }

    ImGui::Text("IPv4:");
    for (const IP4 &ip : nets.ip4s)
    {
        ImGui::SameLine();
        ImGui::Text("%s %s  ", ip.name.c_str(), ip.addressBuffer);
    }
    ImGui::Separator();

    // macOS lists many virtual interfaces (utun, anpi, bridge...) that never
    // carry traffic; hide them by default there so the usage bars stay visible.
#ifdef __APPLE__
    static bool hideIdle = true;
#else
    static bool hideIdle = false;
#endif
    ImGui::Checkbox("Hide idle interfaces", &hideIdle);
    // Idle is per direction: RX lists interfaces that received something,
    // TX the ones that sent something.
    vector<NetDev> shownRx, shownTx;
    for (const NetDev &d : devs)
    {
        if (!hideIdle || d.rx.bytes > 0)
            shownRx.push_back(d);
        if (!hideIdle || d.tx.bytes > 0)
            shownTx.push_back(d);
    }

    // Tables get a fixed height and scroll, so the usage bars below stay on screen.
    float tableHeight = ImGui::GetTextLineHeightWithSpacing() * 7.0f;
    ImGuiTableFlags flags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY;
    if (ImGui::BeginTabBar("NetworkTables"))
    {
        if (ImGui::BeginTabItem("RX"))
        {
            const char *cols[] = {"Interface", "bytes", "packets", "errs", "drop", "fifo", "frame", "compressed", "multicast"};
            if (ImGui::BeginTable("RXTable", 9, flags, ImVec2(0, tableHeight)))
            {
                ImGui::TableSetupScrollFreeze(0, 1);
                for (const char *c : cols)
                    ImGui::TableSetupColumn(c);
                ImGui::TableHeadersRow();
                for (const NetDev &d : shownRx)
                {
                    unsigned long long v[] = {d.rx.bytes, d.rx.packets, d.rx.errs, d.rx.drop,
                                              d.rx.fifo, d.rx.frame, d.rx.compressed, d.rx.multicast};
                    ImGui::TableNextRow();
                    ImGui::TableNextColumn();
                    ImGui::TextUnformatted(d.name.c_str());
                    for (unsigned long long x : v)
                    {
                        ImGui::TableNextColumn();
                        ImGui::Text("%llu", x);
                    }
                }
                ImGui::EndTable();
            }
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("TX"))
        {
            const char *cols[] = {"Interface", "bytes", "packets", "errs", "drop", "fifo", "colls", "carrier", "compressed"};
            if (ImGui::BeginTable("TXTable", 9, flags, ImVec2(0, tableHeight)))
            {
                ImGui::TableSetupScrollFreeze(0, 1);
                for (const char *c : cols)
                    ImGui::TableSetupColumn(c);
                ImGui::TableHeadersRow();
                for (const NetDev &d : shownTx)
                {
                    unsigned long long v[] = {d.tx.bytes, d.tx.packets, d.tx.errs, d.tx.drop,
                                              d.tx.fifo, d.tx.colls, d.tx.carrier, d.tx.compressed};
                    ImGui::TableNextRow();
                    ImGui::TableNextColumn();
                    ImGui::TextUnformatted(d.name.c_str());
                    for (unsigned long long x : v)
                    {
                        ImGui::TableNextColumn();
                        ImGui::Text("%llu", x);
                    }
                }
                ImGui::EndTable();
            }
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }

    ImGui::Separator();
    if (ImGui::BeginTabBar("NetworkUsage"))
    {
        if (ImGui::BeginTabItem("RX usage"))
        {
            ImGui::TextDisabled("Scale: 0 GB - 2 GB");
            for (const NetDev &d : shownRx)
                networkBar(d.name, d.rx.bytes);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("TX usage"))
        {
            ImGui::TextDisabled("Scale: 0 GB - 2 GB");
            for (const NetDev &d : shownTx)
                networkBar(d.name, d.tx.bytes);
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }

    ImGui::End();
}

// Main code
int main(int, char **)
{
    // Setup SDL
    // (Some versions of SDL before <2.0.10 appears to have performance/stalling issues on a minority of Windows systems,
    // depending on whether SDL_INIT_GAMECONTROLLER is enabled or disabled.. updating to latest version of SDL is recommended!)
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER | SDL_INIT_GAMECONTROLLER) != 0)
    {
        printf("Error: %s\n", SDL_GetError());
        return -1;
    }

#ifdef __APPLE__
    // macOS only gives a core profile from GL 3.2, forward compatible.
    const char *glsl_version = "#version 150";
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 2);
#else
    // GL 3.0 + GLSL 130
    const char *glsl_version = "#version 130";
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, 0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
#endif

    // Create window with graphics context
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
    SDL_WindowFlags window_flags = (SDL_WindowFlags)(SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    SDL_Window *window = SDL_CreateWindow("System Monitor", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1280, 720, window_flags);
    SDL_GLContext gl_context = SDL_GL_CreateContext(window);
    SDL_GL_MakeCurrent(window, gl_context);
    SDL_GL_SetSwapInterval(1); // Enable vsync

    // Initialize OpenGL loader
#if defined(IMGUI_IMPL_OPENGL_LOADER_GL3W)
    bool err = gl3wInit() != 0;
#elif defined(IMGUI_IMPL_OPENGL_LOADER_GLEW)
    bool err = glewInit() != GLEW_OK;
#elif defined(IMGUI_IMPL_OPENGL_LOADER_GLAD)
    bool err = gladLoadGL() == 0;
#elif defined(IMGUI_IMPL_OPENGL_LOADER_GLAD2)
    bool err = gladLoadGL((GLADloadfunc)SDL_GL_GetProcAddress) == 0; // glad2 recommend using the windowing library loader instead of the (optionally) bundled one.
#elif defined(IMGUI_IMPL_OPENGL_LOADER_GLBINDING2)
    bool err = false;
    glbinding::Binding::initialize();
#elif defined(IMGUI_IMPL_OPENGL_LOADER_GLBINDING3)
    bool err = false;
    glbinding::initialize([](const char *name) { return (glbinding::ProcAddress)SDL_GL_GetProcAddress(name); });
#else
    bool err = false; // If you use IMGUI_IMPL_OPENGL_LOADER_CUSTOM, your loader is likely to requires some form of initialization.
#endif
    if (err)
    {
        fprintf(stderr, "Failed to initialize OpenGL loader!\n");
        return 1;
    }

    // Setup Dear ImGui context
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    // render bindings
    ImGuiIO &io = ImGui::GetIO();

    // Setup Dear ImGui style
    ImGui::StyleColorsDark();

    // Setup Platform/Renderer backends
    ImGui_ImplSDL2_InitForOpenGL(window, gl_context);
    ImGui_ImplOpenGL3_Init(glsl_version);

    // background color
    // note : you are free to change the style of the application
    ImVec4 clear_color = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);

    // Main loop
    bool done = false;
    const Uint32 frameMs = 1000 / 60; // cap the UI at 60 FPS even without vsync
    while (!done)
    {
        Uint32 frameStart = SDL_GetTicks();
        // Poll and handle events (inputs, window resize, etc.)
        // You can read the io.WantCaptureMouse, io.WantCaptureKeyboard flags to tell if dear imgui wants to use your inputs.
        // - When io.WantCaptureMouse is true, do not dispatch mouse input data to your main application.
        // - When io.WantCaptureKeyboard is true, do not dispatch keyboard input data to your main application.
        // Generally you may always pass all inputs to dear imgui, and hide them from your application based on those two flags.
        // ImGui tabs only react to a click if the cursor was over them on the
        // previous frame. When a press arrives at a new spot (a tap after the
        // cursor jumped, VNC, touch), show ImGui the new position first and
        // hand it the press on the next frame.
        static SDL_Event pendingClick;
        static bool hasPendingClick = false;
        bool holdClick = false;       // this frame only moves the cursor to the click
        bool releasedPending = false; // this frame hands the held press to ImGui
        if (hasPendingClick)
        {
            if (fabsf((float)pendingClick.button.x - io.MousePos.x) <= 1.0f &&
                fabsf((float)pendingClick.button.y - io.MousePos.y) <= 1.0f)
            {
                ImGui_ImplSDL2_ProcessEvent(&pendingClick);
                hasPendingClick = false;
                releasedPending = true;
            }
            else
                holdClick = true;
        }

        SDL_Event event;
        while (!holdClick && SDL_PollEvent(&event))
        {
            if (event.type == SDL_MOUSEBUTTONDOWN && event.button.windowID == SDL_GetWindowID(window) &&
                (fabsf((float)event.button.x - io.MousePos.x) > 1.0f || fabsf((float)event.button.y - io.MousePos.y) > 1.0f))
            {
                pendingClick = event;
                hasPendingClick = true;
                // Don't cancel a press handed over this very frame; the new
                // one gets its own hover frame next time.
                if (!releasedPending)
                    holdClick = true;
                break; // the rest of the queue (the release) waits
            }
            ImGui_ImplSDL2_ProcessEvent(&event);
            if (event.type == SDL_QUIT)
                done = true;
            if (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_CLOSE && event.window.windowID == SDL_GetWindowID(window))
                done = true;
        }

        // Start the Dear ImGui frame
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplSDL2_NewFrame(window);
        // The SDL backend reads the global cursor position, which SDL on X11
        // only refreshes on XInput2 events. Virtual displays (VNC, Xvfb) don't
        // send those, so the cursor looks frozen. Use the window-relative
        // position from regular motion events while the cursor is over us.
        if (SDL_GetMouseFocus() == window)
        {
            int mx, my;
            SDL_GetMouseState(&mx, &my);
            io.MousePos = ImVec2((float)mx, (float)my);
        }
        if (holdClick)
        {
            io.MousePos = ImVec2((float)pendingClick.button.x, (float)pendingClick.button.y);
            io.MouseDown[0] = io.MouseDown[1] = io.MouseDown[2] = false;
        }
        ImGui::NewFrame();

        {
            ImVec2 mainDisplay = io.DisplaySize;
            memoryProcessesWindow("== Memory and Processes ==",
                                  ImVec2((mainDisplay.x / 2) - 20, (mainDisplay.y / 2) + 30),
                                  ImVec2((mainDisplay.x / 2) + 10, 10));
            // --------------------------------------
            systemWindow("== System ==",
                         ImVec2((mainDisplay.x / 2) - 10, (mainDisplay.y / 2) + 30),
                         ImVec2(10, 10));
            // --------------------------------------
            networkWindow("== Network ==",
                          ImVec2(mainDisplay.x - 20, (mainDisplay.y / 2) - 60),
                          ImVec2(10, (mainDisplay.y / 2) + 50));
        }

        // Rendering
        ImGui::Render();
        // On Retina screens the framebuffer is larger than the window.
        int fbWidth, fbHeight;
        SDL_GL_GetDrawableSize(window, &fbWidth, &fbHeight);
        glViewport(0, 0, fbWidth, fbHeight);
        glClearColor(clear_color.x, clear_color.y, clear_color.z, clear_color.w);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        SDL_GL_SwapWindow(window);

        Uint32 spent = SDL_GetTicks() - frameStart;
        if (spent < frameMs)
            SDL_Delay(frameMs - spent);
    }

    // Cleanup
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();

    SDL_GL_DeleteContext(gl_context);
    SDL_DestroyWindow(window);
    SDL_Quit();

    return 0;
}
