#pragma once

#include <string>

namespace chat {

struct Message {
    std::string sender;
    std::string recipient;
    std::string timestamp;
    std::string content;
};

}
