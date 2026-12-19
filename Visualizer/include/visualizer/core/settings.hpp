#pragma once

#include <filesystem>
#include <map>
#include <optional>
#include <string>

namespace Visualizer::Core
{
    // Persistent settings: one "key = value" per line, '#' starts a comment.
    // Unknown keys are kept, so older and newer versions can share a file.
    class Settings
    {
    public:
        Settings() = default;

        // Loads `file`; a missing file gives empty settings. Returns false if
        // the file exists but can't be read.
        bool Load(const std::filesystem::path& file);

        // Writes all values, creating the folder if needed.
        [[nodiscard]] bool Save(const std::filesystem::path& file) const;

        [[nodiscard]] bool Has(const std::string& key) const;
        void Remove(const std::string& key);

        void SetString(const std::string& key, std::string value);
        void SetInt(const std::string& key, long long value);
        void SetFloat(const std::string& key, double value);
        void SetBool(const std::string& key, bool value);

        [[nodiscard]] std::string GetString(const std::string& key,
                                            const std::string& fallback = {}) const;
        [[nodiscard]] long long GetInt(const std::string& key, long long fallback) const;
        [[nodiscard]] double GetFloat(const std::string& key, double fallback) const;
        [[nodiscard]] bool GetBool(const std::string& key, bool fallback) const;

        [[nodiscard]] const std::map<std::string, std::string>& GetValues() const;

    private:
        [[nodiscard]] std::optional<std::string> find(const std::string& key) const;

        std::map<std::string, std::string> m_values;
    };
} // namespace Visualizer::Core
