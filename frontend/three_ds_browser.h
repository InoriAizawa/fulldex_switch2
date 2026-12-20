#pragma once

#include <algorithm>
#include <cctype>
#include <dirent.h>
#include <string>
#include <sys/stat.h>
#include <vector>

namespace ThreeDsBrowser {
struct Entry { std::string name; bool directory; };

// Only show directories and cartridge images. This function never changes files.
inline bool List(const std::string& path, std::vector<Entry>& entries, bool images = false)
{
    entries.clear();
    const std::string folderPath = !path.empty() && path.back() == ':' ? path + "/" : path;
    DIR* dir = opendir(folderPath.c_str());
    if (!dir) return false;
    while (dirent* item = readdir(dir)) {
        const std::string name = item->d_name;
        if (name.empty() || name[0] == '.') continue;
        struct stat st;
        if (stat((path + "/" + name).c_str(), &st)) continue;
        const bool folder = S_ISDIR(st.st_mode);
        std::string lower = name;
        for (char& ch : lower) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        const auto ends = [&](const char* ext) {
            const size_t n = std::char_traits<char>::length(ext);
            return lower.size() >= n && lower.compare(lower.size() - n, n, ext) == 0;
        };
        if (!folder && (!S_ISREG(st.st_mode) ||
            !(images ? (ends(".png") || ends(".jpg") || ends(".jpeg")) : ends(".3ds")))) continue;
        entries.push_back({name, folder});
    }
    closedir(dir);
    std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) {
        if (a.directory != b.directory) return a.directory > b.directory;
        return a.name < b.name;
    });
    return true;
}
}
