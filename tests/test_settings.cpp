// Pins what fl::IniFile does today, so that a replacement shows where it differs.
#include <string>

#include "config/settings.h"
#include "re/test.h"

namespace {

using re::test::check;

}  // namespace

RE_TEST(ini_file_reads_lf_and_crlf) {
    for (const std::string& text :
         {std::string("[a]\nx = 1\ny=2\n"), std::string("[a]\r\nx = 1\r\ny=2\r\n"), std::string("[a]\nx = 1\r\ny=2")}) {
        const fl::IniFile ini(text);
        check(ini.read("a", "x") == "1" && ini.read("a", "y") == "2", "both values");
    }
}

RE_TEST(ini_file_writes_what_it_read) {
    const std::string crlf = "; head\r\n\r\nloose\r\n[unknown]\r\n  spaced  =  out  \r\n# other\r\n\r\n[a]\r\nx=1\r\n";
    check(fl::IniFile(crlf).text() == crlf, "CRLF comes back byte for byte");
    check(fl::IniFile("; c\n\n[a]\nx=1\n").text() == "; c\r\n\r\n[a]\r\nx=1\r\n", "LF becomes CRLF");
    check(fl::IniFile("[a]\nx=1").text() == "[a]\r\nx=1\r\n", "the last line gets an end");
    check(fl::IniFile("").text().empty(), "nothing stays nothing");

    fl::IniFile ini("[a]\r\n  X=1\r\n\r\n[b]\r\n");
    ini.write("a", "x", "2");
    ini.write("a", "y", "3");
    ini.write("c", "z", "4");
    check(ini.text() == "[a]\r\nx = 2\r\ny = 3\r\n\r\n[b]\r\n[c]\r\nz = 4\r\n", "written lines: " + ini.text());
}

RE_TEST(ini_file_keeps_quotes_in_a_value) {
    const std::string line = "folder = \"C:\\\\Games\\\\Freelancer\"";
    const fl::IniFile ini("[game]\r\n" + line + "\r\n");
    check(ini.read("game", "folder") == "\"C:\\\\Games\\\\Freelancer\"", "quotes and backslashes are part of it");
    check(ini.text() == "[game]\r\n" + line + "\r\n", "and are written back");
}

RE_TEST(ini_file_keeps_ansi_bytes) {
    const std::string value = "B\xE4r";
    fl::IniFile ini("[game]\r\nfolder = " + value + "\r\n");
    check(ini.read("game", "folder") == value, "read unchanged");
    ini.write("game", "other", value);
    check(ini.text() == "[game]\r\nfolder = " + value + "\r\nother = " + value + "\r\n", "written unchanged");
}

RE_TEST(ini_file_ignores_case_of_section_and_key) {
    fl::IniFile ini("[DisPlay]\r\nWidth = 800\r\nwidth = 900\r\n");
    check(ini.read("display", "WIDTH") == "800", "the first of two keys counts");
    ini.write("DISPLAY", "width", "1024");
    check(ini.text() == "[DisPlay]\r\nwidth = 1024\r\nwidth = 900\r\n",
          "the section keeps its spelling, the key takes the new one");
}
