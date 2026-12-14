#include "core/personal.h"
#include "util/unicode.h"
#include <algorithm>
#include <cerrno>
#include <fcntl.h>
#include <fstream>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

namespace laren::core {
std::string PersonalWords::key(std::string_view latin) {
    if (latin.empty() || latin.size() > 64 || latin.front() == '\'')
        return {};
    bool letter = false;
    std::string result;
    for (char c : latin) {
        if (c >= 'A' && c <= 'Z')
            c += 'a' - 'A';
        if (c >= 'a' && c <= 'z')
            letter = true;
        else if (c != '\'' && (c < '2' || c > '9'))
            return {};
        result += c;
    }
    return letter ? result : std::string{};
}

bool PersonalWords::valid(std::string_view word) {
    if (word == "=")
        return true;
    if (word.empty() || word.size() > 256 || word.front() == ' ' || word.back() == ' ')
        return false;
    try {
        auto text = util::utf8_to_utf32(word);
        if (text.size() > 128 || util::utf32_to_utf8(text) != word)
            return false;
        bool letter = false;
        for (auto c : text) {
            if ((c >= U'ء' && c <= U'غ') || (c >= U'ف' && c <= U'ي'))
                letter = true;
            else if (c != U' ' && !(c >= U'ً' && c <= U'ْ'))
                return false;
        }
        return letter;
    } catch (const std::invalid_argument&) {
        return false;
    }
}

bool PersonalWords::read(Entries& entries) const {
    struct stat st{};
    if (lstat(path_.c_str(), &st))
        return errno == ENOENT;
    if (!S_ISREG(st.st_mode) || st.st_size > 4 * 1024 * 1024)
        return false;
    std::ifstream stream(path_);
    if (!stream)
        return false;
    std::string line;
    while (std::getline(stream, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.empty() || line.front() == '#')
            continue;
        auto split = line.find('\t');
        if (split == line.npos)
            return false;
        auto k = key(line.substr(0, split));
        auto value = line.substr(split + 1);
        if (k.empty() || !valid(value))
            return false;
        entries[k] = value;
    }
    return stream.eof();
}

bool PersonalWords::reload() {
    Entries current;
    if (!read(current))
        return false;
    entries_.swap(current);
    return true;
}

std::string PersonalWords::get(std::string_view latin) const {
    auto it = entries_.find(key(latin));
    return it == entries_.end() ? std::string() : it->second;
}

bool PersonalWords::set(std::string_view latin, std::string_view choice) {
    const auto spelling = key(latin);
    if (spelling.empty() || (!choice.empty() && !valid(choice)))
        return false;
    auto dir = path_.parent_path();
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    if (ec)
        return false;
    struct Directory {
        int fd;
        ~Directory() {
            if (fd >= 0)
                close(fd);
        }
    } directory{open(dir.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC)};
    if (directory.fd < 0 || flock(directory.fd, LOCK_EX | LOCK_NB))
        return false;
    Entries updated;
    if (!read(updated))
        return false; // Never overwrite a damaged or hand-edited file.
    if (choice.empty())
        updated.erase(spelling);
    else
        updated[spelling] = choice;
    std::string data = "# Personal Arabizi spellings, one saved choice per key.\n";
    for (auto& [k, value] : updated)
        data += k + "\t" + value + "\n";
    if (data.size() > 4 * 1024 * 1024)
        return false;
    std::string tmp = path_.string() + ".XXXXXX";
    int fd = mkostemp(tmp.data(), O_CLOEXEC);
    if (fd < 0)
        return false;
    size_t done = 0;
    while (done < data.size()) {
        auto n = write(fd, data.data() + done, data.size() - done);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            break;
        done += n;
    }
    bool ok = done == data.size() && fsync(fd) == 0;
    if (close(fd) || !ok || rename(tmp.c_str(), path_.c_str())) {
        unlink(tmp.c_str());
        return false;
    }
    entries_.swap(updated);
    return true;
}

} // namespace laren::core
