#include "base/ConfigurationStorage.h"
#include "platform/AppDirectories.h"
#include "rapidjson/memorystream.h"
#include "rapidjson/reader.h"
#include "rapidjson/writer.h"

#include <array>
#include <cerrno>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <new>
#include <stdexcept>
#include <utility>
#include <vector>

#if defined(_WIN32)
#    include <Windows.h>
#else
#    include <fcntl.h>
#    include <sys/stat.h>
#    include <unistd.h>
#endif

namespace cc::detail::configuration
{
namespace
{
constexpr int CurrentVersion = 1;
constexpr unsigned MaxDepth = 64;
// RapidJSON uses 32-bit lengths and signed counters during number scanning.
constexpr size_t MaxJsonBytes = (std::numeric_limits<int>::max)() - 1024;
constexpr char FileName[] = "configuration.json";
using Type = Value::Type;

struct JsonAllocator
{
    static constexpr bool kNeedFree = true;

    void* Malloc(size_t size) { return Realloc(nullptr, 0, size); }
    void* Realloc(void* pointer, size_t, size_t size)
    {
        if (size == 0)
        {
            Free(pointer);
            return nullptr;
        }
        if (auto* result = std::realloc(pointer, size))
            return result;
        throw std::bad_alloc();
    }
    static void Free(void* pointer) { std::free(pointer); }
};

using Encoding = rapidjson::UTF8<>;
using Reader = rapidjson::GenericReader<Encoding, Encoding, JsonAllocator>;

bool validUtf8(std::string_view text)
{
    struct Sink
    {
        void Put(char) {}
    } sink;
    rapidjson::MemoryStream stream(text.data(), text.size());
    // Tell() bounds the loop so escaped U+0000 remains an ordinary character.
    while (stream.Tell() < text.size())
        if (!Encoding::Validate(stream, sink))
            return false;
    return true;
}

template <class Int>
bool readInteger(std::string_view text, Int& value)
{
    const auto end = text.data() + text.size();
    const auto result = std::from_chars(text.data(), end, value);
    return result.ec == std::errc{} && result.ptr == end;
}

bool readNumber(std::string_view text, Value& value)
{
    const bool fractional = text.find_first_of(".eE") != std::string_view::npos;
    if (!fractional && text != "-0")
    {
        if (text.front() == '-')
        {
            int64_t number;
            if (!readInteger(text, number))
                return false;
            value = number;
        }
        else
        {
            uint64_t number;
            if (!readInteger(text, number))
                return false;
            value = number;
        }
        return true;
    }
    if (!fractional)
    {
        value = -0.0;
        return true;
    }

    struct Decimal : rapidjson::BaseReaderHandler<Encoding, Decimal>
    {
        double value{};
        bool Double(double number)
        {
            value = number;
            return std::isfinite(number);
        }
    } decimal;
    Reader reader;
    rapidjson::MemoryStream stream(text.data(), text.size());
    if (!reader.Parse<rapidjson::kParseFullPrecisionFlag>(stream, decimal))
        return false;
    if (decimal.value == 0.0)
    {
        const auto significand = text.substr(0, text.find_first_of("eE"));
        if (significand.find_first_of("123456789") != std::string_view::npos)
            return false; // A nonzero value may not silently underflow to zero.
    }
    value = decimal.value;
    return true;
}

class ConfigReader : public rapidjson::BaseReaderHandler<Encoding, ConfigReader>
{
public:
    Value root;

    bool Null() { return false; }
    bool Bool(bool value) { return append(Value(value)); }
    bool RawNumber(const char* text, rapidjson::SizeType size, bool)
    {
        Value value;
        return readNumber({text, size}, value) && append(std::move(value));
    }
    bool String(const char* text, rapidjson::SizeType size, bool)
    {
        const std::string_view value(text, size);
        return validUtf8(value) && append(Value(value));
    }
    bool Key(const char* text, rapidjson::SizeType size, bool)
    {
        const std::string_view key(text, size);
        auto& frame = _frames.back();
        if (!validUtf8(key) || frame.value.asValueMap().find(key) != frame.value.asValueMap().end())
            return false;
        frame.key.assign(key);
        return true;
    }
    bool StartArray() { return open(Value(ValueVector{})); }
    bool StartObject() { return open(Value(ValueMap{})); }
    bool EndArray(rapidjson::SizeType) { return finish(); }
    bool EndObject(rapidjson::SizeType) { return finish(); }

private:
    struct Frame
    {
        Value value;
        std::string key;
    };
    std::vector<Frame> _frames;

    bool open(Value value)
    {
        // The envelope and its values object are outside the configurable depth.
        if (_frames.size() == MaxDepth + 2)
            return false;
        _frames.push_back({std::move(value), {}});
        return true;
    }
    bool finish()
    {
        auto value = std::move(_frames.back().value);
        _frames.pop_back();
        return append(std::move(value));
    }
    bool append(Value value)
    {
        if (_frames.empty())
            root = std::move(value);
        else
        {
            auto& frame = _frames.back();
            if (frame.value.getType() == Type::VECTOR)
                frame.value.asValueVector().emplace_back(std::move(value));
            else
                return frame.value.asValueMap().emplace(std::move(frame.key), std::move(value)).second;
        }
        return true;
    }
};

bool isUnsigned(Type type)
{
    return type == Type::INT_UI32 || type == Type::INT_UI64;
}

bool equalValues(const Value& a, const Value& b, unsigned depth)
{
    const auto aType = a.getType();
    const auto bType = b.getType();
    if (a.getTypeFamily() == Type::INTEGER && b.getTypeFamily() == Type::INTEGER)
    {
        const bool aUnsigned = isUnsigned(aType);
        const bool bUnsigned = isUnsigned(bType);
        if (aUnsigned == bUnsigned)
            return aUnsigned ? a.asUint64() == b.asUint64() : a.asInt64() == b.asInt64();
        const auto signedValue = (aUnsigned ? b : a).asInt64();
        return signedValue >= 0 && static_cast<uint64_t>(signedValue) == (aUnsigned ? a : b).asUint64();
    }
    const bool aReal = aType == Type::FLOAT || aType == Type::DOUBLE;
    const bool bReal = bType == Type::FLOAT || bType == Type::DOUBLE;
    if ((aReal && b.getTypeFamily() == Type::INTEGER) || (bReal && a.getTypeFamily() == Type::INTEGER))
    {
        // LuaJIT numbers are doubles even for integer literals. Convert the real
        // back to an integer only within range. Rounding the integer loses bits.
        const double n = (aReal ? a : b).asDouble();
        const auto& integer = aReal ? b : a;
        if (!std::isfinite(n) || std::trunc(n) != n || (n == 0 && std::signbit(n)))
            return false;
        if (isUnsigned(integer.getType()))
            return n >= 0 && n < 0x1p64 && static_cast<uint64_t>(n) == integer.asUint64();
        return n >= -0x1p63 && n < 0x1p63 && static_cast<int64_t>(n) == integer.asInt64();
    }
    if (aReal && bReal)
    {
        const auto x = a.asDouble();
        const auto y = b.asDouble();
        return std::isfinite(x) && x == y && std::signbit(x) == std::signbit(y);
    }
    if (aType != bType)
        return false;
    switch (aType)
    {
    case Type::NONE:
        return true;
    case Type::BOOLEAN:
        return a.asBool() == b.asBool();
    case Type::STRING:
        return a.asStringRef() == b.asStringRef();
    case Type::VECTOR:
    {
        const auto& left = a.asValueVector();
        const auto& right = b.asValueVector();
        if (depth == MaxDepth || left.size() != right.size())
            return false;
        for (size_t i = 0; i < left.size(); ++i)
            if (!equalValues(left[i], right[i], depth + 1))
                return false;
        return true;
    }
    case Type::MAP:
    {
        const auto& left = a.asValueMap();
        const auto& right = b.asValueMap();
        if (depth == MaxDepth || left.size() != right.size())
            return false;
        for (const auto& [key, value] : left)
        {
            const auto found = right.find(key);
            if (found == right.end() || !equalValues(value, found->second, depth + 1))
                return false;
        }
        return true;
    }
    default:
        return false;
    }
}

struct JsonText
{
    using Ch = char;
    std::string bytes;
    void Put(char c)
    {
        if (bytes.size() == MaxJsonBytes)
            throw std::length_error("Configuration JSON");
        bytes.push_back(c);
    }
    void Flush() {}
};

using Writer = rapidjson::Writer<JsonText, Encoding, Encoding, JsonAllocator,
                               rapidjson::kWriteValidateEncodingFlag>;

bool writeValue(Writer& writer, const Value& value, unsigned depth);

bool writeMap(Writer& writer, const ValueMap& values, unsigned depth)
{
    if (!writer.StartObject())
        return false;
    for (const auto& [key, value] : values)
        if (key.size() > MaxJsonBytes || !writer.Key(key.data(), static_cast<rapidjson::SizeType>(key.size())) ||
            !writeValue(writer, value, depth))
            return false;
    return writer.EndObject();
}

bool writeValue(Writer& writer, const Value& value, unsigned depth)
{
    const auto type = value.getType();
    if (value.getTypeFamily() == Type::INTEGER)
        return isUnsigned(type) ? writer.Uint64(value.asUint64()) : writer.Int64(value.asInt64());
    switch (type)
    {
    case Type::BOOLEAN:
        return writer.Bool(value.asBool());
    case Type::FLOAT:
    case Type::DOUBLE:
        return std::isfinite(value.asDouble()) && writer.Double(value.asDouble());
    case Type::STRING:
    {
        const auto text = value.asStringRef();
        return text.size() <= MaxJsonBytes && writer.String(text.data(), static_cast<rapidjson::SizeType>(text.size()));
    }
    case Type::MAP:
        return depth < MaxDepth && writeMap(writer, value.asValueMap(), depth + 1);
    case Type::VECTOR:
        if (depth == MaxDepth || !writer.StartArray())
            return false;
        for (const auto& item : value.asValueVector())
            if (!writeValue(writer, item, depth + 1))
                return false;
        return writer.EndArray();
    default:
        // Null can delete an entire key. Nested nulls cannot round-trip through Lua.
        return false;
    }
}

#if defined(_WIN32)
using Path = std::wstring;
using Handle = HANDLE;
const Handle InvalidHandle = INVALID_HANDLE_VALUE;

Path nativePath(std::string_view path)
{
    if (path.size() > (std::numeric_limits<int>::max)())
        throw std::length_error("Configuration path");
    const auto size = static_cast<int>(path.size());
    const int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path.data(), size, nullptr, 0);
    if (count == 0)
        throw std::runtime_error("Configuration path");
    Path result(count, L'\0');
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path.data(), size, result.data(), count) != count)
        throw std::runtime_error("Configuration path");
    for (auto& c : result)
        if (c == L'/')
            c = L'\\';
    if (result.starts_with(L"\\\\"))
        return L"\\\\?\\UNC\\" + result.substr(2);
    return L"\\\\?\\" + result;
}

bool closeFile(Handle file) { return CloseHandle(file) != FALSE; }
#else
using Path = std::string;
using Handle = int;
constexpr Handle InvalidHandle = -1;
Path nativePath(std::string_view path) { return Path(path); }
bool closeFile(Handle file) { return ::close(file) == 0; }
#endif

class File
{
public:
    explicit File(Handle handle) : handle(handle) {}
    ~File()
    {
        if (handle != InvalidHandle)
            closeFile(handle);
    }
    File(const File&) = delete;
    File& operator=(const File&) = delete;

    bool close() { return closeFile(std::exchange(handle, InvalidHandle)); }
    Handle handle;
};

enum class ReadResult
{
    Ok,
    Missing,
    Error
};

ReadResult readFile(const Path& path, std::string& bytes)
{
#if defined(_WIN32)
    File file(CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                          OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
    if (file.handle == InvalidHandle)
    {
        const auto error = GetLastError();
        if (error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND)
            return ReadResult::Error;
        // GetFileAttributesW observes a dangling final symlink without following it.
        if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES)
            return ReadResult::Error;
        const auto attributesError = GetLastError();
        return attributesError == ERROR_FILE_NOT_FOUND || attributesError == ERROR_PATH_NOT_FOUND
                   ? ReadResult::Missing : ReadResult::Error;
    }
    BY_HANDLE_FILE_INFORMATION info{};
    if (GetFileType(file.handle) != FILE_TYPE_DISK || !GetFileInformationByHandle(file.handle, &info) ||
        (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || info.nFileSizeHigh != 0 ||
        info.nFileSizeLow > MaxJsonBytes)
        return ReadResult::Error;
#else
    File file(::open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NONBLOCK));
    if (file.handle == InvalidHandle)
    {
        if (errno != ENOENT)
            return ReadResult::Error;
        struct stat entry{};
        // A dangling final symlink is present but unreadable.
        return ::lstat(path.c_str(), &entry) < 0 && errno == ENOENT ? ReadResult::Missing : ReadResult::Error;
    }
    struct stat info{};
    if (::fstat(file.handle, &info) != 0 || !S_ISREG(info.st_mode) || info.st_size < 0 ||
        static_cast<uint64_t>(info.st_size) > MaxJsonBytes)
        return ReadResult::Error;
#endif
    std::array<char, 16384> buffer;
    for (;;)
    {
#if defined(_WIN32)
        DWORD count;
        if (!::ReadFile(file.handle, buffer.data(), static_cast<DWORD>(buffer.size()), &count, nullptr))
            return ReadResult::Error;
#else
        const auto count = ::read(file.handle, buffer.data(), buffer.size());
        if (count < 0)
        {
            if (errno == EINTR)
                continue;
            return ReadResult::Error;
        }
#endif
        if (count == 0)
            return file.close() ? ReadResult::Ok : ReadResult::Error;
        if (static_cast<size_t>(count) > MaxJsonBytes - bytes.size())
            return ReadResult::Error;
        bytes.append(buffer.data(), static_cast<size_t>(count));
    }
}

bool writeFile(const Path& path, std::string_view bytes)
{
    Path temporary;
    Handle handle = InvalidHandle;
#if defined(_WIN32)
    const auto prefix = path + L".tmp-" + std::to_wstring(GetCurrentProcessId()) + L"-";
    for (unsigned i = 0; i != 256; ++i)
    {
        temporary = prefix + std::to_wstring(i);
        handle = CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (handle != InvalidHandle)
            break;
        const auto error = GetLastError();
        if (error != ERROR_FILE_EXISTS && error != ERROR_ALREADY_EXISTS)
            return false;
    }
#else
    temporary = path + ".tmp-XXXXXX";
    handle = ::mkstemp(temporary.data());
#endif
    if (handle == InvalidHandle)
        return false;

    File file(handle);
    while (!bytes.empty())
    {
        constexpr size_t Chunk = 64 * 1024;
        const auto count = bytes.size() < Chunk ? bytes.size() : Chunk;
#if defined(_WIN32)
        DWORD written;
        if (!::WriteFile(file.handle, bytes.data(), static_cast<DWORD>(count), &written, nullptr) || written != count)
            break;
#else
        const auto written = ::write(file.handle, bytes.data(), count);
        if (written < 0 && errno == EINTR)
            continue;
        if (written != static_cast<ssize_t>(count))
            break;
#endif
        bytes.remove_prefix(count);
    }
    const bool closed = file.close();
#if defined(_WIN32)
    if (closed && bytes.empty() && MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING))
        return true;
    DeleteFileW(temporary.c_str());
#else
    if (closed && bytes.empty() && ::rename(temporary.c_str(), path.c_str()) == 0)
        return true;
    ::unlink(temporary.c_str());
#endif
    return false;
}
} // namespace

LoadResult load(ValueMap& values)
{
    try
    {
        const auto directory = queryAppDirectory(AppDirectory::PersistentData);
        if (directory.status == DirectoryStatus::NotInitialized)
            return LoadResult::Retry;
        if (directory.status != DirectoryStatus::Ok)
            return LoadResult::Failed;

        std::string bytes;
        switch (readFile(nativePath(directory.path + FileName), bytes))
        {
        case ReadResult::Missing:
            values.clear();
            return LoadResult::Loaded;
        case ReadResult::Error:
            return LoadResult::Failed;
        case ReadResult::Ok:
            break;
        }
        // MemoryStream uses NUL to signify EOF, so raw NUL must not hide trailing input.
        if (bytes.find('\0') != std::string::npos)
            return LoadResult::Failed;
        std::string_view text(bytes);
        if (text.starts_with("\xef\xbb\xbf"))
            text.remove_prefix(3);
        rapidjson::MemoryStream stream(text.data(), text.size());
        Reader reader;
        ConfigReader parsed;
        constexpr unsigned Flags = rapidjson::kParseValidateEncodingFlag | rapidjson::kParseIterativeFlag |
                                   rapidjson::kParseNumbersAsStringsFlag;
        if (!reader.Parse<Flags>(stream, parsed) || parsed.root.getType() != Type::MAP)
            return LoadResult::Failed;
        auto& envelope = parsed.root.asValueMap();
        const auto version = envelope.find("version");
        const auto data = envelope.find("values");
        if (envelope.size() != 2 || version == envelope.end() || version->second.getTypeFamily() != Type::INTEGER ||
            !equalValues(version->second, Value(CurrentVersion), 0) || data == envelope.end() ||
            data->second.getType() != Type::MAP)
            return LoadResult::Failed;
        values.swap(data.value().asValueMap());
        return LoadResult::Loaded;
    }
    catch (...)
    {
        return LoadResult::Failed;
    }
}

bool save(const ValueMap& values)
{
    try
    {
        JsonText output;
        Writer writer(output);
        if (!writer.StartObject() || !writer.Key("version") || !writer.Int(CurrentVersion) || !writer.Key("values") ||
            !writeMap(writer, values, 0) || !writer.EndObject() || !writer.IsComplete())
            return false;
        output.Put('\n');

        const auto directory = ensureAppDirectory(AppDirectory::PersistentData, {});
        return directory.status == DirectoryStatus::Ok &&
               writeFile(nativePath(directory.path + FileName), output.bytes);
    }
    catch (...)
    {
        return false;
    }
}

bool equal(const Value& a, const Value& b)
{
    return equalValues(a, b, 0);
}
} // namespace cc::detail::configuration
