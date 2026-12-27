#include "core/session_store.h"
#include "core/phase_math.h"
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cstdlib>
#include <cctype>
#include <iomanip>

namespace ps {

void UndoStack::Push(const AppSettings& state) {
    undo_.push_back(state);
    if (undo_.size() > kMaxDepth) undo_.erase(undo_.begin());
    redo_.clear();
}

bool UndoStack::Undo(AppSettings& current) {
    if (undo_.empty()) return false;
    redo_.push_back(current);
    current = undo_.back();
    undo_.pop_back();
    return true;
}

bool UndoStack::Redo(AppSettings& current) {
    if (redo_.empty()) return false;
    undo_.push_back(current);
    current = redo_.back();
    redo_.pop_back();
    return true;
}

void UndoStack::Clear() {
    undo_.clear();
    redo_.clear();
}

static std::string EscapeJson(const std::string& s) {
    std::string o;
    o.reserve(s.size() + 8);
    for (char c : s) {
        switch (c) {
        case '"':  o += "\\\""; break;
        case '\\': o += "\\\\"; break;
        case '\n': o += "\\n"; break;
        case '\r': o += "\\r"; break;
        case '\t': o += "\\t"; break;
        default:
            if (static_cast<unsigned char>(c) >= 0x20) o.push_back(c);
            break;
        }
    }
    return o;
}

static constexpr std::streamoff kMaxJsonFileBytes = 16 * 1024 * 1024; // 16 MB safety cap
static constexpr size_t kMaxIntArrayElements = 64;
static constexpr size_t kMaxSessions = 4096;

static bool ReadTextFile(const std::wstring& path, std::string& content) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f) return false;
    std::streamoff size = f.tellg();
    if (size <= 0 || size > kMaxJsonFileBytes) return false;
    f.seekg(0, std::ios::beg);
    content.resize(static_cast<size_t>(size));
    if (!f.read(content.data(), size)) {
        content.clear();
        return false;
    }
    return !content.empty();
}

static bool WriteTextFile(const std::wstring& path, const std::string& content) {
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    f.write(content.data(), static_cast<std::streamsize>(content.size()));
    return f.good();
}

static bool ExtractJsonNumber(const std::string& src, const char* key, double& val) {
    std::string pat = std::string("\"") + key + "\"";
    size_t p = src.find(pat);
    if (p == std::string::npos) return false;
    p = src.find(':', p + pat.size());
    if (p == std::string::npos) return false;
    ++p;
    while (p < src.size() && std::isspace(static_cast<unsigned char>(src[p]))) ++p;
    char* end = nullptr;
    double d = std::strtod(src.c_str() + p, &end);
    if (end == src.c_str() + p || !std::isfinite(d)) return false;
    val = d;
    return true;
}

static bool ExtractJsonBool(const std::string& src, const char* key, bool& val) {
    std::string pat = std::string("\"") + key + "\"";
    size_t p = src.find(pat);
    if (p == std::string::npos) return false;
    p = src.find(':', p + pat.size());
    if (p == std::string::npos) return false;
    ++p;
    while (p < src.size() && std::isspace(static_cast<unsigned char>(src[p]))) ++p;
    if (src.compare(p, 4, "true") == 0) { val = true; return true; }
    if (src.compare(p, 5, "false") == 0) { val = false; return true; }
    return false;
}

static bool ExtractJsonString(const std::string& src, const char* key, std::string& val) {
    std::string pat = std::string("\"") + key + "\"";
    size_t p = src.find(pat);
    if (p == std::string::npos) return false;
    p = src.find(':', p + pat.size());
    if (p == std::string::npos) return false;
    p = src.find('"', p + 1);
    if (p == std::string::npos) return false;
    ++p;
    std::string out;
    while (p < src.size() && src[p] != '"') {
        if (src[p] == '\\' && p + 1 < src.size()) {
            ++p;
            switch (src[p]) {
            case '"': out.push_back('"'); break;
            case '\\': out.push_back('\\'); break;
            case 'n': out.push_back('\n'); break;
            case 'r': out.push_back('\r'); break;
            case 't': out.push_back('\t'); break;
            default: out.push_back(src[p]); break;
            }
        } else {
            out.push_back(src[p]);
        }
        ++p;
    }
    if (p >= src.size()) return false;
    val = out;
    return true;
}

static bool ExtractIntArray(const std::string& src, const char* key, std::vector<int>& out) {
    std::string pat = std::string("\"") + key + "\"";
    size_t p = src.find(pat);
    if (p == std::string::npos) return false;
    p = src.find('[', p + pat.size());
    if (p == std::string::npos) return false;
    size_t end = src.find(']', p + 1);
    if (end == std::string::npos) return false;
    out.clear();
    size_t cur = p + 1;
    while (cur < end && out.size() < kMaxIntArrayElements) {
        while (cur < end && (std::isspace(static_cast<unsigned char>(src[cur])) || src[cur] == ',')) ++cur;
        if (cur >= end) break;
        char* ep = nullptr;
        long v = std::strtol(src.c_str() + cur, &ep, 10);
        if (ep == src.c_str() + cur) break;
        out.push_back(static_cast<int>(v));
        cur = static_cast<size_t>(ep - src.c_str());
    }
    return true;
}

bool SaveSettings(const std::wstring& path, const AppSettings& s) {
    std::ostringstream o;
    o << "{\n"
      << "  \"version\": 1,\n"
      << "  \"lightTheme\": " << (s.lightTheme ? "true" : "false") << ",\n"
      << "  \"activeView\": " << s.activeView << ",\n"
      << "  \"sceneIndex\": " << s.sceneIndex << ",\n"
      << "  \"viewMode\": " << s.viewMode << ",\n"
      << "  \"curtainFrac\": " << std::fixed << std::setprecision(4) << s.curtainFrac << ",\n"
      << "  \"simPollHz\": " << s.simPollHz << ",\n"
      << "  \"targetCapHz\": " << std::setprecision(2) << s.targetCapHz << ",\n"
      << "  \"acousticClick\": " << (s.acousticClick ? "true" : "false") << "\n"
      << "}\n";
    return WriteTextFile(path, o.str());
}

bool LoadSettings(const std::wstring& path, AppSettings& out, bool* wasCorrupt) {
    if (wasCorrupt) *wasCorrupt = false;
    std::string text;
    if (!ReadTextFile(path, text)) return false;

    double ver = 0.0;
    if (text.find('{') == std::string::npos || text.find('}') == std::string::npos || !ExtractJsonNumber(text, "version", ver)) {
        if (wasCorrupt) *wasCorrupt = true;
        return false;
    }

    AppSettings tmp = out;
    ExtractJsonBool(text, "lightTheme", tmp.lightTheme);
    double d = 0.0;
    if (ExtractJsonNumber(text, "activeView", d)) tmp.activeView = std::clamp(static_cast<int>(d), 0, 3);
    if (ExtractJsonNumber(text, "sceneIndex", d)) tmp.sceneIndex = std::clamp(static_cast<int>(d), 0, 2);
    if (ExtractJsonNumber(text, "viewMode", d)) tmp.viewMode = std::clamp(static_cast<int>(d), 0, 2);
    if (ExtractJsonNumber(text, "curtainFrac", d)) tmp.curtainFrac = static_cast<float>(std::clamp(d, 0.05, 0.95));
    if (ExtractJsonNumber(text, "simPollHz", d)) {
        int hz = static_cast<int>(std::llround(d));
        const int valid[] = { 0, 125, 250, 500, 1000, 2000, 4000, 8000 };
        bool ok = false;
        for (int v : valid) if (v == hz) ok = true;
        if (ok) tmp.simPollHz = hz;
    }
    if (ExtractJsonNumber(text, "targetCapHz", d)) tmp.targetCapHz = (d <= 0.0) ? 0.0 : std::clamp(d, 30.0, 540.0);
    ExtractJsonBool(text, "acousticClick", tmp.acousticClick);
    out = tmp;
    return true;
}

bool SaveSessions(const std::wstring& path, const std::vector<SessionRecord>& list) {
    std::ostringstream o;
    o << "{\n  \"version\": 1,\n  \"sessions\": [\n";
    for (size_t i = 0; i < list.size(); ++i) {
        const auto& r = list[i];
        o << "    {\n"
          << "      \"id\": \"" << EscapeJson(r.id) << "\",\n"
          << "      \"label\": \"" << EscapeJson(r.label) << "\",\n"
          << "      \"timestamp\": \"" << EscapeJson(r.timestamp) << "\",\n"
          << "      \"source\": \"" << EscapeJson(r.source) << "\",\n"
          << "      \"pollHz\": " << std::fixed << std::setprecision(2) << FiniteOr(r.pollHz) << ",\n"
          << "      \"refreshHz\": " << std::setprecision(2) << FiniteOr(r.refreshHz) << ",\n"
          << "      \"meanPktsPerFrame\": " << std::setprecision(3) << FiniteOr(r.meanPktsPerFrame) << ",\n"
          << "      \"beatHz\": " << std::setprecision(2) << FiniteOr(r.beatHz) << ",\n"
          << "      \"rawRipplePct\": " << std::setprecision(2) << FiniteOr(r.rawRipplePct) << ",\n"
          << "      \"resampledRipplePct\": " << std::setprecision(2) << FiniteOr(r.resampledRipplePct) << ",\n"
          << "      \"jitterP99Ms\": " << std::setprecision(3) << FiniteOr(r.jitterP99Ms) << ",\n"
          << "      \"droppedPackets\": " << r.droppedPackets << ",\n"
          << "      \"durationMs\": " << r.durationMs << ",\n"
          << "      \"phaseHist24\": [";
        for (size_t k = 0; k < r.phaseHist24.size(); ++k) {
            if (k > 0) o << ",";
            o << r.phaseHist24[k];
        }
        o << "]\n    }" << (i + 1 < list.size() ? "," : "") << "\n";
    }
    o << "  ]\n}\n";
    return WriteTextFile(path, o.str());
}

bool LoadSessions(const std::wstring& path, std::vector<SessionRecord>& out, bool* wasCorrupt) {
    if (wasCorrupt) *wasCorrupt = false;
    std::string text;
    if (!ReadTextFile(path, text)) return false;

    size_t arrStart = text.find("\"sessions\"");
    if (arrStart == std::string::npos) {
        if (wasCorrupt) *wasCorrupt = true;
        return false;
    }
    arrStart = text.find('[', arrStart);
    if (arrStart == std::string::npos) {
        if (wasCorrupt) *wasCorrupt = true;
        return false;
    }

    std::vector<SessionRecord> parsed;
    size_t pos = arrStart + 1;
    while (parsed.size() < kMaxSessions) {
        size_t objStart = text.find('{', pos);
        if (objStart == std::string::npos) break;
        size_t objEnd = text.find('}', objStart);
        if (objEnd == std::string::npos) {
            if (wasCorrupt) *wasCorrupt = true;
            return false;
        }
        std::string obj = text.substr(objStart, objEnd - objStart + 1);
        SessionRecord r{};
        double d = 0.0;
        ExtractJsonString(obj, "id", r.id);
        ExtractJsonString(obj, "label", r.label);
        ExtractJsonString(obj, "timestamp", r.timestamp);
        ExtractJsonString(obj, "source", r.source);
        if (ExtractJsonNumber(obj, "pollHz", d)) r.pollHz = d;
        if (ExtractJsonNumber(obj, "refreshHz", d)) r.refreshHz = d;
        if (ExtractJsonNumber(obj, "meanPktsPerFrame", d)) r.meanPktsPerFrame = d;
        if (ExtractJsonNumber(obj, "beatHz", d)) r.beatHz = d;
        if (ExtractJsonNumber(obj, "rawRipplePct", d)) r.rawRipplePct = d;
        if (ExtractJsonNumber(obj, "resampledRipplePct", d)) r.resampledRipplePct = d;
        if (ExtractJsonNumber(obj, "jitterP99Ms", d)) r.jitterP99Ms = d;
        if (ExtractJsonNumber(obj, "droppedPackets", d)) r.droppedPackets = static_cast<int>(d);
        if (ExtractJsonNumber(obj, "durationMs", d)) r.durationMs = static_cast<int>(d);
        ExtractIntArray(obj, "phaseHist24", r.phaseHist24);
        if (r.phaseHist24.size() != 24) r.phaseHist24.assign(24, 0);
        if (!r.id.empty() || !r.label.empty()) parsed.push_back(std::move(r));
        pos = objEnd + 1;
    }
    out = std::move(parsed);
    return true;
}

bool ExportSessionsCsv(const std::wstring& path, const std::vector<SessionRecord>& list) {
    std::ostringstream o;
    o << "id,label,timestamp,source,poll_hz,refresh_hz,pkts_per_frame,beat_hz,raw_ripple_pct,resampled_ripple_pct,jitter_p99_ms,dropped_packets,duration_ms\n";
    for (const auto& r : list) {
        auto csvSafe = [](const std::string& s) {
            std::string cleaned;
            cleaned.reserve(s.size() + 2);
            // Neutralize spreadsheet formula injection (OWASP CSV Injection)
            if (!s.empty()) {
                char first = s[0];
                if (first == '=' || first == '+' || first == '-' || first == '@' || first == '\t' || first == '\r') {
                    cleaned.push_back('\'');
                }
            }
            for (char c : s) {
                if (c != '\n' && c != '\r') cleaned.push_back(c);
            }
            std::string out = "\"";
            out.reserve(cleaned.size() + 4);
            for (char c : cleaned) {
                if (c == '"') out += "\"\"";
                else out.push_back(c);
            }
            out.push_back('"');
            return out;
        };
        o << csvSafe(r.id) << ","
          << csvSafe(r.label) << ","
          << csvSafe(r.timestamp) << ","
          << csvSafe(r.source) << ","
          << std::fixed << std::setprecision(2) << r.pollHz << ","
          << std::setprecision(2) << r.refreshHz << ","
          << std::setprecision(3) << r.meanPktsPerFrame << ","
          << std::setprecision(2) << r.beatHz << ","
          << std::setprecision(2) << r.rawRipplePct << ","
          << std::setprecision(2) << r.resampledRipplePct << ","
          << std::setprecision(3) << r.jitterP99Ms << ","
          << r.droppedPackets << ","
          << r.durationMs << "\n";
    }
    return WriteTextFile(path, o.str());
}

} // namespace ps
