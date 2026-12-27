#pragma once
#include <string>
#include <vector>
#include <cstdint>

namespace ps {

struct AppSettings {
    bool lightTheme = false;
    int activeView = 0;          // 0=Phase Bench, 1=Harmonic Matrix, 2=Controller, 3=Compare
    int sceneIndex = 0;          // 0=Vernier Horizon, 1=Deep Space, 2=FPS Sightline
    int viewMode = 0;            // 0=Split A/B, 1=Full Raw, 2=Full Resampled
    float curtainFrac = 0.50f;   // 0.05..0.95
    int simPollHz = 1000;        // 0=Live Hardware, else 125/250/500/1000/2000/4000/8000
    double targetCapHz = 0.0;    // 0=Native Display Hz, else 160/144/120/90/60
    bool acousticClick = false;
    bool autoSweepDefault = false;
};

struct SessionRecord {
    std::string id;
    std::string label;
    std::string timestamp;
    std::string source;          // "LIVE MOUSE", "DUALSENSE EDGE", "AUTO SWEEP"
    double pollHz = 0.0;
    double refreshHz = 0.0;
    double meanPktsPerFrame = 0.0;
    double beatHz = 0.0;
    double rawRipplePct = 0.0;
    double resampledRipplePct = 0.0;
    double jitterP99Ms = 0.0;
    int droppedPackets = 0;
    int durationMs = 5000;
    std::vector<int> phaseHist24;  // 24 bins (15 deg each)
};

// Simple Undo/Redo stack for user setting edits (theme, curtain, poll Hz, VRR cap, scene, view mode)
class UndoStack {
public:
    void Push(const AppSettings& state);
    bool CanUndo() const { return undo_.size() > 0; }
    bool CanRedo() const { return redo_.size() > 0; }
    bool Undo(AppSettings& current);
    bool Redo(AppSettings& current);
    void Clear();
private:
    std::vector<AppSettings> undo_;
    std::vector<AppSettings> redo_;
    static constexpr size_t kMaxDepth = 64;
};

// Minimal zero-dependency JSON persistence (safe against corrupt/truncated files).
bool SaveSettings(const std::wstring& path, const AppSettings& s);
bool LoadSettings(const std::wstring& path, AppSettings& out, bool* wasCorrupt = nullptr);

bool SaveSessions(const std::wstring& path, const std::vector<SessionRecord>& list);
bool LoadSessions(const std::wstring& path, std::vector<SessionRecord>& out, bool* wasCorrupt = nullptr);

bool ExportSessionsCsv(const std::wstring& path, const std::vector<SessionRecord>& list);

} // namespace ps
