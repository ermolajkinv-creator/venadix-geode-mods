#pragma once
#include <string>
#include <string_view>

namespace jukebox {
inline std::string linuxSetupCommand(std::string_view setup, std::string_view key,
                                    std::string_view encodedConverter) {
    // bash receives the unmodified script as one argument even when the user's
    // interactive shell is different. The other arguments contain only hex/base64.
    std::string command = "bash -c '";
    for (char ch : setup) {
        if (ch == '\'') command += "'\\''";
        else command += ch;
    }
    command += "' winter-jukebox '";
    command += key;
    command += "' '";
    for (size_t i = 0; i < encodedConverter.size(); i += 76) {
        command += encodedConverter.substr(i, 76);
        command += '\n';
    }
    return command + "'";
}
}
