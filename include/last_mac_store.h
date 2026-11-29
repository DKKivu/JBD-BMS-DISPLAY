#pragma once
#include <string>

namespace bms {

class ILastMacStore {
public:
    virtual ~ILastMacStore() = default;
    virtual std::string load() = 0;
    virtual void        save(const std::string& mac) = 0;
    virtual void        clear() = 0;
};

class PreferencesLastMacStore : public ILastMacStore {
public:
    std::string load() override;
    void        save(const std::string& mac) override;
    void        clear() override;
};

}  // namespace bms