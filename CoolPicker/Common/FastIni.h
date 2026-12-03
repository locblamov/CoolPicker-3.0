#pragma once
#ifndef COOLPICKER_FAST_INI_H
#define COOLPICKER_FAST_INI_H

#include <windows.h>
#include <string>
#include <map>
#include <vector>
#include <cstdio>

namespace CoolPicker3
{
    class FastIni
    {
    public:
        static FastIni& Instance()
        {
            static FastIni s_instance;
            return s_instance;
        }

        void EnsureLoaded(const std::wstring& iniPath)
        {
            if (m_loaded && m_path == iniPath) return;
            m_path = iniPath;
            m_data.clear();
            m_loaded = true;

            HANDLE hFile = CreateFileW(iniPath.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                       NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
            if (hFile == INVALID_HANDLE_VALUE) return;

            DWORD size = GetFileSize(hFile, NULL);
            if (size > 0 && size < 10 * 1024 * 1024) // max 10MB safety limit
            {
                std::vector<char> buffer(size + 4, 0);
                DWORD bytesRead = 0;
                if (ReadFile(hFile, buffer.data(), size, &bytesRead, NULL) && bytesRead > 0)
                {
                    ParseBuffer(buffer.data(), bytesRead);
                }
            }
            CloseHandle(hFile);
        }

        int GetInt(const std::wstring& section, const std::wstring& key, int defaultVal)
        {
            auto sIt = m_data.find(section);
            if (sIt != m_data.end())
            {
                auto kIt = sIt->second.find(key);
                if (kIt != sIt->second.end())
                {
                    try {
                        return std::stoi(kIt->second);
                    } catch (...) {
                        return defaultVal;
                    }
                }
            }
            return defaultVal;
        }

        std::wstring GetString(const std::wstring& section, const std::wstring& key, const std::wstring& defaultVal)
        {
            auto sIt = m_data.find(section);
            if (sIt != m_data.end())
            {
                auto kIt = sIt->second.find(key);
                if (kIt != sIt->second.end())
                {
                    return kIt->second;
                }
            }
            return defaultVal;
        }

        void SetInt(const std::wstring& section, const std::wstring& key, int val, bool flushToDisk = true)
        {
            wchar_t buf[32];
            swprintf_s(buf, 32, L"%d", val);
            SetString(section, key, buf, flushToDisk);
        }

        static BOOL FastWritePrivateProfileString(LPCWSTR app, LPCWSTR key, LPCWSTR val, LPCWSTR file)
        {
            // Explicitly cast to the Win32 API signature to resolve ambiguous overload
            typedef BOOL (__stdcall *PWritePrivateProfileStringW)(LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR);
            return ((PWritePrivateProfileStringW)WritePrivateProfileStringW)(app, key, val, file);
        }

        void SetString(const std::wstring& section, const std::wstring& key, const std::wstring& val, bool flushToDisk = true)
        {
            m_data[section][key] = val;
            if (flushToDisk && !m_path.empty())
            {
                FastWritePrivateProfileString(section.c_str(), key.c_str(), val.c_str(), m_path.c_str());
            }
        }

        void Reload(const std::wstring& iniPath)
        {
            m_loaded = false;
            EnsureLoaded(iniPath);
        }

    private:
        FastIni() : m_loaded(false) {}

        bool m_loaded;
        std::wstring m_path;
        std::map<std::wstring, std::map<std::wstring, std::wstring>> m_data;

        void ParseBuffer(const char* buf, DWORD len)
        {
            std::wstring content;
            if (len >= 2 && (unsigned char)buf[0] == 0xFF && (unsigned char)buf[1] == 0xFE)
            {
                // UTF-16 LE
                content.assign((const wchar_t*)(buf + 2), (len - 2) / sizeof(wchar_t));
            }
            else
            {
                // Try UTF-8 first
                int wlen = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, buf, len, NULL, 0);
                if (wlen > 0)
                {
                    content.resize(wlen);
                    MultiByteToWideChar(CP_UTF8, 0, buf, len, &content[0], wlen);
                }
                else
                {
                    // Fallback to ANSI / Default ACP
                    wlen = MultiByteToWideChar(CP_ACP, 0, buf, len, NULL, 0);
                    if (wlen > 0)
                    {
                        content.resize(wlen);
                        MultiByteToWideChar(CP_ACP, 0, buf, len, &content[0], wlen);
                    }
                }
            }

            std::wstring currentSection;
            size_t start = 0;
            while (start < content.size())
            {
                size_t end = content.find_first_of(L"\r\n", start);
                if (end == std::wstring::npos) end = content.size();
                std::wstring line = content.substr(start, end - start);
                start = (end < content.size() && (content[end] == L'\r' || content[end] == L'\n')) ? end + 1 : end;
                if (start < content.size() && content[start - 1] == L'\r' && content[start] == L'\n') start++;

                // Trim whitespace
                size_t p1 = line.find_first_not_of(L" \t");
                if (p1 == std::wstring::npos) continue;
                size_t p2 = line.find_last_not_of(L" \t");
                line = line.substr(p1, p2 - p1 + 1);
                if (line.empty() || line[0] == L';' || line[0] == L'#') continue;

                if (line.front() == L'[' && line.back() == L']')
                {
                    currentSection = line.substr(1, line.size() - 2);
                }
                else
                {
                    size_t eq = line.find(L'=');
                    if (eq != std::wstring::npos && !currentSection.empty())
                    {
                        std::wstring k = line.substr(0, eq);
                        std::wstring v = line.substr(eq + 1);
                        size_t kp1 = k.find_first_not_of(L" \t");
                        size_t kp2 = k.find_last_not_of(L" \t");
                        if (kp1 != std::wstring::npos) k = k.substr(kp1, kp2 - kp1 + 1);
                        size_t vp1 = v.find_first_not_of(L" \t");
                        size_t vp2 = v.find_last_not_of(L" \t");
                        if (vp1 != std::wstring::npos) v = v.substr(vp1, vp2 - vp1 + 1); else v = L"";
                        m_data[currentSection][k] = v;
                    }
                }
            }
        }
    };
}

#endif // COOLPICKER_FAST_INI_H
