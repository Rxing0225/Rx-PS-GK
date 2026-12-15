#pragma once
constexpr int tabLimit = 6;
struct DocumentTab {
    Doc data;
    list<State> undoSteps, redoSteps;
    Str path, source, protectedPath, report;
    FileRevision projectRevision;
    uint64_t savedVersion = 0;
    int scroll = 0, stampX = -1, stampY = -1;
    bool showHistory = false;
    double scale = 1;
    int panX = 0, panY = 0;
    recovery::Snapshot recovery;
};
array<DocumentTab, tabLimit> tabs;
int tabCount = 1, activeTab = 0;
bool startPage = true;
Str tabTitle(int index) {
    const auto& path = index == activeTab ? origin : tabs[index].source;
    return path.empty() ? L"未命名" : leaf(path);
}
bool tabDirty(int index) {
    return index == activeTab ? dirty() : tabs[index].data.id != tabs[index].savedVersion;
}
Str protectedPSD, compatibilityReport;
FileRevision projectRevision;
Str documentName(const Str& path) {
    return path.empty() ? L"未命名" : leaf(path);
}
Str absolutePath(const Str& path) {
    wchar_t dest[32768];
    auto n = GetFullPathNameW(path.c_str(), DWORD(size(dest)), dest, nullptr);
    return n && n < size(dest) ? Str(dest, n) : path;
}
bool sameDocument(const Str& first, const Str& second) {
    if (first.empty() || second.empty())
        return false;
    if (CompareStringOrdinal(absolutePath(first).c_str(), -1, absolutePath(second).c_str(), -1, TRUE) ==
        CSTR_EQUAL)
        return true;
    auto identify = [](const Str& name, BY_HANDLE_FILE_INFORMATION& info) {
        HANDLE handle = CreateFileW(name.c_str(), FILE_READ_ATTRIBUTES,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                    OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (handle == INVALID_HANDLE_VALUE)
            return false;
        bool ok = GetFileInformationByHandle(handle, &info) != 0;
        CloseHandle(handle);
        return ok;
    };
    BY_HANDLE_FILE_INFORMATION a{}, b{};
    return identify(first, a) && identify(second, b) &&
           a.dwVolumeSerialNumber == b.dwVolumeSerialNumber && a.nFileIndexHigh == b.nFileIndexHigh &&
           a.nFileIndexLow == b.nFileIndexLow;
}
int findTab(const Str& path) {
    for (int i = 0; i < tabCount; ++i)
        if (sameDocument(path, i == activeTab ? origin : tabs[i].source) ||
            sameDocument(path, i == activeTab ? project : tabs[i].path))
            return i;
    return -1;
}
vector<Str> recentPaths;
constexpr int recentLimit = 10;
void recentFiles(bool store) {
#ifndef MZ_GUI_TEST
    auto file = prefsFile();
    if (file.empty())
        return;
    // Hex encoding keeps Unicode paths intact in a legacy ANSI INI file.
    constexpr wchar_t digits[] = L"0123456789abcdef";
    for (int i = 0; i < recentLimit; ++i) {
        auto key = num(i);
        if (store) {
            Str value;
            if (i < int(recentPaths.size()))
                for (unsigned c : recentPaths[i])
                    for (int shift : {12, 8, 4, 0})
                        value += digits[(c >> shift) & 15];
            WritePrivateProfileStringW(L"Recent", key.c_str(), value.empty() ? nullptr : value.c_str(),
                                       file.c_str());
        } else {
            wchar_t value[16385]{};
            auto n = GetPrivateProfileStringW(L"Recent", key.c_str(), L"", value, DWORD(size(value)),
                                             file.c_str());
            if (!n || n % 4 || n >= size(value) - 1)
                continue;
            Str path;
            for (unsigned j = 0; j < n; j += 4) {
                unsigned c = 0;
                bool valid = true;
                for (unsigned k = j; k < j + 4; ++k) {
                    auto at = wcschr(digits, value[k]);
                    valid &= at && *at;
                    c = (c << 4) | (at ? unsigned(at - digits) & 15 : 0);
                }
                if (!valid || !c) {
                    path.clear();
                    break;
                }
                path += wchar_t(c);
            }
            if (!path.empty())
                recentPaths.push_back(move(path));
        }
    }
#else
    (void)store;
#endif
}
void rememberFile(const Str& path) noexcept {
    try {
        Str full = absolutePath(path);
        auto it = find_if(recentPaths.begin(), recentPaths.end(), [&](const Str& old) {
            return CompareStringOrdinal(old.c_str(), -1, full.c_str(), -1, TRUE) == CSTR_EQUAL;
        });
        if (it != recentPaths.end())
            recentPaths.erase(it);
        recentPaths.insert(recentPaths.begin(), move(full));
        if (recentPaths.size() > recentLimit)
            recentPaths.resize(recentLimit);
        recentFiles(true);
    } catch (...) {
    }
}
