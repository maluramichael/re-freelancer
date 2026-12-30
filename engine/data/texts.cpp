// The numbering is known from Librelancer (MIT, Data/InfocardManager.cs).
#include "data/texts.h"

#include <cctype>
#include <cstdlib>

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

// The value of name="..." in a tag, "" without one.
std::string attribute(const std::string& tag, const std::string& name) {
    const size_t at = tag.find(name + "=\"");
    if (at == std::string::npos) return "";
    const size_t from = at + name.size() + 2;
    const size_t end = tag.find('"', from);
    return end == std::string::npos ? "" : tag.substr(from, end - from);
}

// <TRA data mask>: the bits of the mask are set as data says. Bit 0 is bold; bit 3 marks the font of the titles
// (assumption: only the title of the credits has it).
int attributes(const std::string& tag, int before) {
    const int mask = std::atoi(attribute(tag, "mask").c_str());
    return (before & ~mask) | (std::atoi(attribute(tag, "data").c_str()) & mask);
}

}  // namespace

std::vector<CardLine> card_lines(const std::string& xml) {
    constexpr int kBold = 1, kTitleFont = 8;
    std::vector<CardLine> lines;
    std::string text;
    int style = 0;
    bool centered = false;
    for (size_t at = xml.find('<'); at != std::string::npos; at = xml.find('<', at + 1)) {
        const size_t end = xml.find('>', at);
        if (end == std::string::npos) break;
        const std::string tag = xml.substr(at, end - at + 1);
        if (tag.compare(0, 5, "<TRA ") == 0) {
            style = attributes(tag, style);
        } else if (tag.compare(0, 6, "<JUST ") == 0) {
            centered = attribute(tag, "loc") == "center";
        } else if (tag == "<TEXT>") {
            const size_t close = xml.find("</TEXT>", end);
            if (close == std::string::npos) break;
            text += xml.substr(end + 1, close - end - 1);
        } else if (tag == "<PARA/>") {
            lines.push_back({unmarked(unescaped(text)), (style & kBold) != 0, (style & kTitleFont) != 0, centered});
            text.clear();
        }
    }
    return lines;
}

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
        if (path.empty()) {
            tell(install.log, "left out: EXE/" + files[i] + " (texts)");
            continue;
        }
        const Bytes bytes = read_file(path);
        const ResourceTexts dll = parse_resource_dll({bytes.data(), bytes.size()});
        const auto base = static_cast<std::uint32_t>(i) << 16;
        for (const auto& name : dll.names) texts.names.emplace(base + name.first, name.second);
        for (const auto& card : dll.infocards) texts.infocards.emplace(base + card.first, card.second);
    }
    return texts;
}

}  // namespace fl
