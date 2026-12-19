#include "visualizer/core/settings.hpp"

#include <charconv>
#include <format>
#include <fstream>
#include <system_error>

namespace Visualizer::Core
{
    namespace
    {
        std::string trim(std::string_view text)
        {
            const auto first = text.find_first_not_of(" \t\r\n");
            if (first == std::string_view::npos)
                return {};
            const auto last = text.find_last_not_of(" \t\r\n");
            return std::string(text.substr(first, last - first + 1));
        }

        template <typename T> std::optional<T> parse(const std::string& text)
        {
            T value {};
            const char* end = text.data() + text.size();
            const auto [pointer, error] = std::from_chars(text.data(), end, value);
            if (error != std::errc {} || pointer != end)
                return std::nullopt;
            return value;
        }
    } // namespace

    bool Settings::Load(const std::filesystem::path& file)
    {
        std::error_code error;
        if (!std::filesystem::exists(file, error))
            return true;

        std::ifstream input(file);
        if (!input)
            return false;

        std::string line;
        while (std::getline(input, line)) {
            const std::string content = trim(line.substr(0, line.find('#')));
            const auto equals = content.find('=');
            if (content.empty() || equals == std::string::npos)
                continue;

            std::string key = trim(std::string_view(content).substr(0, equals));
            if (!key.empty())
                m_values[std::move(key)] = trim(std::string_view(content).substr(equals + 1));
        }
        return true;
    }

    bool Settings::Save(const std::filesystem::path& file) const
    {
        std::error_code error;
        if (file.has_parent_path())
            std::filesystem::create_directories(file.parent_path(), error);

        std::ofstream output(file, std::ios::trunc);
        if (!output)
            return false;

        output << "# Scanner Visualizer settings\n";
        for (const auto& [key, value] : m_values)
            output << key << " = " << value << '\n';
        return static_cast<bool>(output);
    }

    bool Settings::Has(const std::string& key) const
    {
        return m_values.contains(key);
    }

    void Settings::Remove(const std::string& key)
    {
        m_values.erase(key);
    }

    void Settings::SetString(const std::string& key, std::string value)
    {
        // Values are single-line: a newline or '#' would break the file.
        for (char& character : value)
            if (character == '\n' || character == '\r' || character == '#')
                character = ' ';
        m_values[key] = trim(value);
    }

    void Settings::SetInt(const std::string& key, long long value)
    {
        m_values[key] = std::to_string(value);
    }

    void Settings::SetFloat(const std::string& key, double value)
    {
        m_values[key] = std::format("{}", value); // shortest exact form
    }

    void Settings::SetBool(const std::string& key, bool value)
    {
        m_values[key] = value ? "true" : "false";
    }

    std::optional<std::string> Settings::find(const std::string& key) const
    {
        const auto found = m_values.find(key);
        if (found == m_values.end())
            return std::nullopt;
        return found->second;
    }

    std::string Settings::GetString(const std::string& key, const std::string& fallback) const
    {
        return find(key).value_or(fallback);
    }

    long long Settings::GetInt(const std::string& key, long long fallback) const
    {
        const auto text = find(key);
        return text ? parse<long long>(*text).value_or(fallback) : fallback;
    }

    double Settings::GetFloat(const std::string& key, double fallback) const
    {
        const auto text = find(key);
        return text ? parse<double>(*text).value_or(fallback) : fallback;
    }

    bool Settings::GetBool(const std::string& key, bool fallback) const
    {
        const auto text = find(key);
        if (!text)
            return fallback;
        if (*text == "true" || *text == "1" || *text == "yes" || *text == "on")
            return true;
        if (*text == "false" || *text == "0" || *text == "no" || *text == "off")
            return false;
        return fallback;
    }

    const std::map<std::string, std::string>& Settings::GetValues() const
    {
        return m_values;
    }
} // namespace Visualizer::Core
