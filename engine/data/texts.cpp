// The numbering is known from Librelancer (MIT, Data/InfocardManager.cs).
#include "data/texts.h"

#include <cctype>

#include "assets/dll.h"
#include "core/files.h"

namespace fl {
namespace {

std::string unescaped(std::string text) {
    static const std::pair<const char*, char> signs[] = {
        {"&lt;", '<'}, {"&gt;", '>'}, {"&quot;", '"'}, {"&apos;", '\''}, {"&amp;", '&'}};
    for (const auto& sign : signs) {
        const std::string from = sign.first;
        for (size_t at = text.find(from); at != std::string::npos; at = text.find(from, at + 1))
            text.replace(at, from.size(), 1, sign.second);
    }
    return text;
}

// The German texts mark the gender of a name with %M behind it; nothing of it is shown.
std::string unmarked(std::string text) {
    for (size_t at = text.find("%M"); at != std::string::npos; at = text.find("%M", at)) {
        const bool word_goes_on = at + 2 < text.size() && std::isalnum(static_cast<unsigned char>(text[at + 2])) != 0;
        if (word_goes_on)
            at += 2;
        else
            text.erase(at, 2);
    }
    return text;
}

}  // namespace

std::string plain_words(const std::string& xml) {
    static const std::string open = "<TEXT>", close = "</TEXT>";
    std::string words;
    for (size_t at = xml.find(open); at != std::string::npos; at = xml.find(open, at)) {
        at += open.size();
        const size_t end = xml.find(close, at);
        if (end == std::string::npos) break;
        if (!words.empty()) words += ' ';
        words += xml.substr(at, end - at);
    }
    return unmarked(unescaped(words));
}

std::string Texts::card(std::uint32_t id) const {
    const auto found = infocards.find(id);
    return found == infocards.end() ? std::string() : plain_words(found->second);
}

std::string Texts::name(std::uint32_t id) const {
    const auto found = names.find(id);
    return found == names.end() ? std::string() : unmarked(found->second);
}

Texts load_texts(const Install& install) {
    std::vector<std::string> files{"resources.dll"};
    files.insert(files.end(), install.resource_dlls.begin(), install.resource_dlls.end());
    Texts texts;
    for (size_t i = 0; i < files.size(); ++i) {
        const std::string path = resolve(install.root, "EXE/" + files[i]);
        if (path.empty()) continue;
        const Bytes bytes = read_file(path);
        const ResourceTexts dll = parse_resource_dll({bytes.data(), bytes.size()});
        const auto base = static_cast<std::uint32_t>(i) << 16;
        for (const auto& name : dll.names) texts.names.emplace(base + name.first, name.second);
        for (const auto& card : dll.infocards) texts.infocards.emplace(base + card.first, card.second);
    }
    return texts;
}

}  // namespace fl
