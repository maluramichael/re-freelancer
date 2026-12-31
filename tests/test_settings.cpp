// Pins what fl::IniFile does today, so that a replacement shows where it differs.
#include <string>

#include "config/settings.h"
#include "re/file.h"
#include "re/test.h"

namespace {

using re::test::check;

}  // namespace

RE_TEST(ini_file_reads_lf_and_crlf) {
    for (const std::string& text :
         {std::string("[a]\nx = 1\ny=2\n"), std::string("[a]\r\nx = 1\r\ny=2\r\n"), std::string("[a]\nx = 1\r\ny=2")}) {
        const re::IniFile ini = fl::new_ini(text);
        check(ini.get("a", "x").value_or("") == "1" && ini.get("a", "y").value_or("") == "2", "both values");
    }
}

RE_TEST(ini_file_writes_what_it_read) {
    const std::string crlf = "; head\r\n\r\nloose\r\n[unknown]\r\n  spaced  =  out  \r\n# other\r\n\r\n[a]\r\nx=1\r\n";
    check(fl::new_ini(crlf).text() == crlf, "CRLF comes back byte for byte");
    check(fl::new_ini("; c\n\n[a]\nx=1\n").text() == "; c\n\n[a]\nx=1\n", "an existing file keeps its line ends");
    check(fl::new_ini("[a]\nx=1").text() == "[a]\nx=1\n", "the last line gets an end");
    check(fl::new_ini("").text().empty(), "nothing stays nothing");

    re::IniFile ini = fl::new_ini("[a]\r\n  X=1\r\n\r\n[b]\r\n");
    ini.set("a", "x", "2");
    ini.set("a", "y", "3");
    ini.set("c", "z", "4");
    check(ini.text() == "[a]\r\nx = 2\r\ny = 3\r\n\r\n[b]\r\n[c]\r\nz = 4\r\n", "written lines: " + ini.text());
}

RE_TEST(ini_file_keeps_quotes_in_a_value) {
    const std::string line = "folder = \"C:\\\\Games\\\\Freelancer\"";
    const re::IniFile ini = fl::new_ini("[game]\r\n" + line + "\r\n");
    check(ini.get("game", "folder").value_or("") == "\"C:\\\\Games\\\\Freelancer\"",
          "quotes and backslashes are part of it");
    check(ini.text() == "[game]\r\n" + line + "\r\n", "and are written back");
}

// The file is in the code page of the system, the engine reads and writes UTF-8.
RE_TEST(ini_file_keeps_ansi_bytes) {
    const std::string bytes = "B\xE4r";
    re::IniFile ini = fl::new_ini("[game]\r\nfolder = " + bytes + "\r\n");
    check(ini.get("game", "folder") == re::from_ansi(bytes), "read as UTF-8");
    ini.set("game", "other", re::from_ansi(bytes));
    check(ini.text() == "[game]\r\nfolder = " + bytes + "\r\nother = " + bytes + "\r\n", "written as it was");
}

RE_TEST(ini_file_ignores_case_of_section_and_key) {
    re::IniFile ini = fl::new_ini("[DisPlay]\r\nWidth = 800\r\nwidth = 900\r\n");
    check(ini.get("display", "WIDTH").value_or("") == "800", "the first of two keys counts");
    ini.set("DISPLAY", "width", "1024");
    check(ini.text() == "[DisPlay]\r\nwidth = 1024\r\nwidth = 900\r\n",
          "the section keeps its spelling, the key takes the new one");
}
