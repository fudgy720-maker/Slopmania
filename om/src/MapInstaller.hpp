#pragma once

#include <functional>
#include <string>

class MapInstaller {
public:
    using StatusCallback = std::function<void(const std::string&)>;

    bool prepareLibrary();
    int installFromUsb(const StatusCallback& status);
};
