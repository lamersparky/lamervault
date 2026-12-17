#include <algorithm>
#include <array>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#ifdef __unix__
#include <sys/stat.h>
#include <sys/types.h>
#include <termios.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;

static constexpr const char* APP_NAME = "LamerVault";
static constexpr const char* APP_VERSION = "1.0.0";
static constexpr std::string_view VAULT_MAGIC = "LMRVLT01";
static constexpr std::size_t MAX_FILE_SIZE = 64U * 1024U * 1024U;

struct Json {
    using Array = std::vector<Json>;
    using Object = std::map<std::string, Json>;
    std::variant<std::nullptr_t, bool, double, std::string, Array, Object> value;

    Json() : value(nullptr) {}
    Json(std::nullptr_t) : value(nullptr) {}
    Json(bool v) : value(v) {}
    Json(double v) : value(v) {}
    Json(std::string v) : value(std::move(v)) {}
    Json(const char* v) : value(std::string(v)) {}
    Json(Array v) : value(std::move(v)) {}
    Json(Object v) : value(std::move(v)) {}

    bool is_object() const { return std::holds_alternative<Object>(value); }
    bool is_array() const { return std::holds_alternative<Array>(value); }
    const Object& object() const { return std::get<Object>(value); }
    const Array& array() const { return std::get<Array>(value); }
};

static void append_utf8(std::string& out, std::uint32_t cp) {
    if (cp <= 0x7F) out.push_back(static_cast<char>(cp));
    else if (cp <= 0x7FF) {
        out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp <= 0xFFFF) {
        out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
        out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
}

class JsonParser {
public:
    explicit JsonParser(std::string_view input) : input_(input) {}

    Json parse() {
        skip_ws();
        Json result = parse_value();
        skip_ws();
        if (pos_ != input_.size()) fail("unexpected trailing content");
        return result;
    }

private:
    std::string_view input_;
    std::size_t pos_ = 0;

    [[noreturn]] void fail(const std::string& message) const {
        throw std::runtime_error("JSON parse error at byte " + std::to_string(pos_) + ": " + message);
    }

    void skip_ws() {
        while (pos_ < input_.size() && (input_[pos_] == ' ' || input_[pos_] == '\n' || input_[pos_] == '\r' || input_[pos_] == '\t')) ++pos_;
    }

    bool consume(char c) {
        if (pos_ < input_.size() && input_[pos_] == c) { ++pos_; return true; }
        return false;
    }

    static int hex_value(char c) {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return 10 + c - 'a';
        if (c >= 'A' && c <= 'F') return 10 + c - 'A';
        return -1;
    }

    std::uint32_t parse_u16() {
        if (pos_ + 4 > input_.size()) fail("incomplete unicode escape");
        std::uint32_t cp = 0;
        for (int i = 0; i < 4; ++i) {
            int h = hex_value(input_[pos_++]);
            if (h < 0) fail("invalid unicode escape");
            cp = (cp << 4) | static_cast<std::uint32_t>(h);
        }
        return cp;
    }

    std::string parse_string() {
        if (!consume('"')) fail("expected string");
        std::string out;
        while (pos_ < input_.size()) {
            unsigned char c = static_cast<unsigned char>(input_[pos_++]);
            if (c == '"') return out;
            if (c < 0x20) fail("unescaped control character in string");
            if (c != '\\') { out.push_back(static_cast<char>(c)); continue; }
            if (pos_ >= input_.size()) fail("incomplete escape");
            char e = input_[pos_++];
            switch (e) {
                case '"': out.push_back('"'); break;
                case '\\': out.push_back('\\'); break;
                case '/': out.push_back('/'); break;
                case 'b': out.push_back('\b'); break;
                case 'f': out.push_back('\f'); break;
                case 'n': out.push_back('\n'); break;
                case 'r': out.push_back('\r'); break;
                case 't': out.push_back('\t'); break;
                case 'u': {
                    std::uint32_t cp = parse_u16();
                    if (cp >= 0xD800 && cp <= 0xDBFF) {
                        if (pos_ + 2 > input_.size() || input_[pos_] != '\\' || input_[pos_ + 1] != 'u') fail("missing low surrogate");
                        pos_ += 2;
                        std::uint32_t low = parse_u16();
                        if (low < 0xDC00 || low > 0xDFFF) fail("invalid low surrogate");
                        cp = 0x10000 + (((cp - 0xD800) << 10) | (low - 0xDC00));
                    } else if (cp >= 0xDC00 && cp <= 0xDFFF) fail("unexpected low surrogate");
                    append_utf8(out, cp);
                    break;
                }
                default: fail("unknown escape sequence");
            }
        }
        fail("unterminated string");
    }

    Json parse_number() {
        std::size_t start = pos_;
        if (consume('-')) {}
        if (consume('0')) {
        } else {
            if (pos_ >= input_.size() || !std::isdigit(static_cast<unsigned char>(input_[pos_]))) fail("invalid number");
            while (pos_ < input_.size() && std::isdigit(static_cast<unsigned char>(input_[pos_]))) ++pos_;
        }
        if (consume('.')) {
            if (pos_ >= input_.size() || !std::isdigit(static_cast<unsigned char>(input_[pos_]))) fail("invalid fraction");
            while (pos_ < input_.size() && std::isdigit(static_cast<unsigned char>(input_[pos_]))) ++pos_;
        }
        if (pos_ < input_.size() && (input_[pos_] == 'e' || input_[pos_] == 'E')) {
            ++pos_;
            if (pos_ < input_.size() && (input_[pos_] == '+' || input_[pos_] == '-')) ++pos_;
            if (pos_ >= input_.size() || !std::isdigit(static_cast<unsigned char>(input_[pos_]))) fail("invalid exponent");
            while (pos_ < input_.size() && std::isdigit(static_cast<unsigned char>(input_[pos_]))) ++pos_;
        }
        std::string token(input_.substr(start, pos_ - start));
        char* end = nullptr;
        double value = std::strtod(token.c_str(), &end);
        if (!end || *end != '\0') fail("invalid number value");
        return Json(value);
    }

    Json parse_value() {
        skip_ws();
        if (pos_ >= input_.size()) fail("expected value");
        char c = input_[pos_];
        if (c == '"') return Json(parse_string());
        if (c == '{') {
            ++pos_;
            Json::Object object;
            skip_ws();
            if (consume('}')) return Json(std::move(object));
            while (true) {
                skip_ws();
                if (pos_ >= input_.size() || input_[pos_] != '"') fail("expected object key");
                std::string key = parse_string();
                skip_ws();
                if (!consume(':')) fail("expected ':'");
                Json value = parse_value();
                object.insert_or_assign(std::move(key), std::move(value));
                skip_ws();
                if (consume('}')) break;
                if (!consume(',')) fail("expected ',' or '}'");
            }
            return Json(std::move(object));
        }
        if (c == '[') {
            ++pos_;
            Json::Array array;
            skip_ws();
            if (consume(']')) return Json(std::move(array));
            while (true) {
                array.push_back(parse_value());
                skip_ws();
                if (consume(']')) break;
                if (!consume(',')) fail("expected ',' or ']'");
            }
            return Json(std::move(array));
        }
        if (input_.substr(pos_, 4) == "true") { pos_ += 4; return Json(true); }
        if (input_.substr(pos_, 5) == "false") { pos_ += 5; return Json(false); }
        if (input_.substr(pos_, 4) == "null") { pos_ += 4; return Json(nullptr); }
        if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) return parse_number();
        fail("unexpected token");
    }
};

static std::string json_escape(std::string_view input) {
    std::ostringstream out;
    for (unsigned char c : input) {
        switch (c) {
            case '"': out << "\\\""; break;
            case '\\': out << "\\\\"; break;
            case '\b': out << "\\b"; break;
            case '\f': out << "\\f"; break;
            case '\n': out << "\\n"; break;
            case '\r': out << "\\r"; break;
            case '\t': out << "\\t"; break;
            default:
                if (c < 0x20) out << "\\u" << std::hex << std::setw(4) << std::setfill('0') << static_cast<int>(c) << std::dec;
                else out << static_cast<char>(c);
        }
    }
    return out.str();
}

static std::string json_dump(const Json& j) {
    if (std::holds_alternative<std::nullptr_t>(j.value)) return "null";
    if (auto p = std::get_if<bool>(&j.value)) return *p ? "true" : "false";
    if (auto p = std::get_if<double>(&j.value)) {
        std::ostringstream out; out << std::setprecision(17) << *p; return out.str();
    }
    if (auto p = std::get_if<std::string>(&j.value)) return "\"" + json_escape(*p) + "\"";
    if (auto p = std::get_if<Json::Array>(&j.value)) {
        std::string out = "[";
        for (std::size_t i = 0; i < p->size(); ++i) { if (i) out += ','; out += json_dump((*p)[i]); }
        return out + "]";
    }
    const auto& object = std::get<Json::Object>(j.value);
    std::string out = "{";
    bool first = true;
    for (const auto& [key, value] : object) {
        if (!first) out += ',';
        first = false;
        out += "\"" + json_escape(key) + "\":" + json_dump(value);
    }
    return out + "}";
}

struct Entry {
    std::string title;
    std::string url;
    std::string username;
    std::string password;
    std::string notes;
};

static std::string normalize_key(std::string_view s) {
    std::string out;
    for (unsigned char c : s) if (std::isalnum(c)) out.push_back(static_cast<char>(std::tolower(c)));
    return out;
}

static const Json* find_alias(const Json::Object& object, const std::vector<std::string>& aliases) {
    for (const auto& [key, value] : object) {
        std::string nk = normalize_key(key);
        for (const auto& alias : aliases) if (nk == normalize_key(alias)) return &value;
    }
    return nullptr;
}

static std::string json_scalar_string(const Json* value) {
    if (!value) return {};
    if (auto p = std::get_if<std::string>(&value->value)) return *p;
    if (auto p = std::get_if<double>(&value->value)) { std::ostringstream out; out << std::setprecision(17) << *p; return out.str(); }
    if (auto p = std::get_if<bool>(&value->value)) return *p ? "true" : "false";
    return {};
}

static bool has_alias(const Json::Object& object, const std::vector<std::string>& aliases) {
    return find_alias(object, aliases) != nullptr;
}

static std::string field(const Json::Object& object, const std::vector<std::string>& aliases) {
    return json_scalar_string(find_alias(object, aliases));
}

static void collect_json_entries(const Json& node, std::vector<Entry>& found, std::size_t& encrypted_skips) {
    if (node.is_array()) {
        for (const auto& child : node.array()) collect_json_entries(child, found, encrypted_skips);
        return;
    }
    if (!node.is_object()) return;

    const auto& obj = node.object();
    const std::vector<std::string> passwords = {"password", "pass", "passwordValue", "password_value", "passwd"};
    const std::vector<std::string> encrypted = {"encryptedPassword", "encrypted_password", "passwordEncrypted"};
    const std::vector<std::string> urls = {"url", "origin", "originUrl", "origin_url", "hostname", "host", "website", "loginUrl", "signonRealm"};
    const std::vector<std::string> users = {"username", "user", "userName", "usernameValue", "username_value", "login", "email"};
    const std::vector<std::string> titles = {"name", "title", "site", "websiteName"};

    bool plain_password = has_alias(obj, passwords);
    bool encrypted_password = has_alias(obj, encrypted);
    bool looks_like_record = plain_password || encrypted_password;

    if (plain_password) {
        Entry e;
        e.password = field(obj, passwords);
        e.username = field(obj, users);
        e.url = field(obj, urls);
        e.title = field(obj, titles);
        if (e.title.empty()) e.title = !e.url.empty() ? e.url : (!e.username.empty() ? e.username : "Imported login");
        found.push_back(std::move(e));
    } else if (encrypted_password && looks_like_record) {
        ++encrypted_skips;
    }

    // Don't recurse through a recognized credential object: nested metadata is not another login.
    if (!looks_like_record) {
        for (const auto& [key, value] : obj) {
            (void)key;
            if (value.is_array() || value.is_object()) collect_json_entries(value, found, encrypted_skips);
        }
    }
}

static std::vector<std::vector<std::string>> parse_csv(std::string_view input) {
    std::vector<std::vector<std::string>> rows;
    std::vector<std::string> row;
    std::string cell;
    bool quoted = false;
    for (std::size_t i = 0; i < input.size(); ++i) {
        char c = input[i];
        if (quoted) {
            if (c == '"') {
                if (i + 1 < input.size() && input[i + 1] == '"') { cell.push_back('"'); ++i; }
                else quoted = false;
            } else cell.push_back(c);
        } else {
            if (c == '"' && cell.empty()) quoted = true;
            else if (c == ',') { row.push_back(std::move(cell)); cell.clear(); }
            else if (c == '\n') { row.push_back(std::move(cell)); cell.clear(); rows.push_back(std::move(row)); row.clear(); }
            else if (c == '\r') {
                if (i + 1 < input.size() && input[i + 1] == '\n') ++i;
                row.push_back(std::move(cell)); cell.clear(); rows.push_back(std::move(row)); row.clear();
            } else cell.push_back(c);
        }
    }
    if (quoted) throw std::runtime_error("CSV contains an unterminated quoted field");
    if (!cell.empty() || !row.empty()) { row.push_back(std::move(cell)); rows.push_back(std::move(row)); }
    if (!rows.empty() && !rows[0].empty() && rows[0][0].size() >= 3 && static_cast<unsigned char>(rows[0][0][0]) == 0xEF && static_cast<unsigned char>(rows[0][0][1]) == 0xBB && static_cast<unsigned char>(rows[0][0][2]) == 0xBF) {
        rows[0][0].erase(0, 3);
    }
    return rows;
}

static std::optional<std::size_t> header_index(const std::vector<std::string>& header, const std::vector<std::string>& aliases) {
    for (std::size_t i = 0; i < header.size(); ++i) {
        std::string h = normalize_key(header[i]);
        for (const auto& alias : aliases) if (h == normalize_key(alias)) return i;
    }
    return std::nullopt;
}

static std::string csv_cell(const std::vector<std::string>& row, std::optional<std::size_t> index) {
    if (!index || *index >= row.size()) return {};
    return row[*index];
}

static std::vector<Entry> import_csv_text(std::string_view text) {
    auto rows = parse_csv(text);
    if (rows.size() < 2) throw std::runtime_error("CSV has no password records");
    const auto& h = rows.front();
    auto i_pass = header_index(h, {"password", "passwd", "pass"});
    auto i_user = header_index(h, {"username", "user", "login", "email"});
    auto i_url = header_index(h, {"url", "origin", "hostname", "website", "loginUrl", "signonRealm"});
    auto i_title = header_index(h, {"name", "title", "site"});
    if (!i_pass) throw std::runtime_error("CSV password column was not found; expected a 'password' header");

    std::vector<Entry> entries;
    for (std::size_t r = 1; r < rows.size(); ++r) {
        const auto& row = rows[r];
        if (row.empty()) continue;
        Entry e;
        e.password = csv_cell(row, i_pass);
        e.username = csv_cell(row, i_user);
        e.url = csv_cell(row, i_url);
        e.title = csv_cell(row, i_title);
        if (e.password.empty() && e.username.empty() && e.url.empty() && e.title.empty()) continue;
        if (e.title.empty()) e.title = !e.url.empty() ? e.url : (!e.username.empty() ? e.username : "Imported login");
        entries.push_back(std::move(e));
    }
    return entries;
}

static std::string read_text_file(const fs::path& path) {
    std::error_code ec;
    auto size = fs::file_size(path, ec);
    if (ec) throw std::runtime_error("cannot read file size: " + ec.message());
    if (size > MAX_FILE_SIZE) throw std::runtime_error("file is larger than the 64 MiB safety limit");
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("cannot open file: " + path.string());
    std::ostringstream buffer;
    buffer << in.rdbuf();
    if (!in.good() && !in.eof()) throw std::runtime_error("error reading file: " + path.string());
    return buffer.str();
}

static std::uint64_t fnv1a64(std::string_view data) {
    std::uint64_t hash = 14695981039346656037ULL;
    for (unsigned char c : data) { hash ^= c; hash *= 1099511628211ULL; }
    return hash;
}

static void obfuscate_in_place(std::string& data) {
    // This fixed, public reversible transform is obfuscation only. It is NOT cryptography.
    std::uint32_t state = 0x6D2B79F5U;
    constexpr std::string_view seed_text = "LamerVault portable reversible obfuscation v1";
    for (unsigned char c : seed_text) { state ^= c; state *= 16777619U; }
    for (std::size_t i = 0; i < data.size(); ++i) {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        std::uint8_t mask = static_cast<std::uint8_t>((state >> ((i & 3U) * 8U)) ^ ((i * 37U + 0xA7U) & 0xFFU));
        data[i] = static_cast<char>(static_cast<std::uint8_t>(data[i]) ^ mask);
    }
}

static Json entries_to_json(const std::vector<Entry>& entries) {
    Json::Array arr;
    arr.reserve(entries.size());
    for (const auto& e : entries) {
        Json::Object obj;
        obj.emplace("title", Json(e.title));
        obj.emplace("url", Json(e.url));
        obj.emplace("username", Json(e.username));
        obj.emplace("password", Json(e.password));
        obj.emplace("notes", Json(e.notes));
        arr.emplace_back(std::move(obj));
    }
    Json::Object root;
    root.emplace("format", Json("lamervault"));
    root.emplace("version", Json(1.0));
    root.emplace("entries", Json(std::move(arr)));
    return Json(std::move(root));
}

static std::vector<Entry> json_to_entries(const Json& root) {
    if (!root.is_object()) throw std::runtime_error("vault data is not a JSON object");
    const auto& obj = root.object();
    auto f = obj.find("format");
    if (f == obj.end() || json_scalar_string(&f->second) != "lamervault") throw std::runtime_error("this file is not a LamerVault data file");
    auto it = obj.find("entries");
    if (it == obj.end() || !it->second.is_array()) throw std::runtime_error("vault has no valid entries array");
    std::vector<Entry> entries;
    for (const auto& item : it->second.array()) {
        if (!item.is_object()) continue;
        const auto& o = item.object();
        Entry e;
        e.title = field(o, {"title"});
        e.url = field(o, {"url"});
        e.username = field(o, {"username"});
        e.password = field(o, {"password"});
        e.notes = field(o, {"notes"});
        entries.push_back(std::move(e));
    }
    return entries;
}

class Vault {
public:
    explicit Vault(fs::path path) : path_(std::move(path)) {}

    const fs::path& path() const { return path_; }
    const std::vector<Entry>& entries() const { return entries_; }
    std::vector<Entry>& entries() { return entries_; }

    void load() {
        entries_.clear();
        if (!fs::exists(path_)) return;
        std::string raw = read_text_file(path_);
        if (raw.size() < VAULT_MAGIC.size() + 8) throw std::runtime_error("vault file is incomplete or damaged");
        if (std::string_view(raw.data(), VAULT_MAGIC.size()) != VAULT_MAGIC) throw std::runtime_error("unrecognized vault file header");
        std::uint64_t expected = 0;
        for (int i = 0; i < 8; ++i) expected |= static_cast<std::uint64_t>(static_cast<unsigned char>(raw[VAULT_MAGIC.size() + i])) << (i * 8);
        std::string payload = raw.substr(VAULT_MAGIC.size() + 8);
        obfuscate_in_place(payload);
        if (fnv1a64(payload) != expected) throw std::runtime_error("vault integrity check failed; file may be damaged or altered");
        Json parsed = JsonParser(payload).parse();
        entries_ = json_to_entries(parsed);
    }

    void save() const {
        fs::path parent = path_.parent_path();
        if (parent.empty()) parent = ".";
        std::error_code ec;
        fs::create_directories(parent, ec);
        if (ec) throw std::runtime_error("cannot create vault directory: " + ec.message());

        std::string payload = json_dump(entries_to_json(entries_));
        std::uint64_t sum = fnv1a64(payload);
        obfuscate_in_place(payload);
        std::string output(VAULT_MAGIC);
        for (int i = 0; i < 8; ++i) output.push_back(static_cast<char>((sum >> (i * 8)) & 0xFF));
        output += payload;

        fs::path temp = path_;
#ifdef __unix__
        temp += ".tmp." + std::to_string(static_cast<long long>(::getpid()));
#else
        temp += ".tmp";
#endif
        {
            std::ofstream out(temp, std::ios::binary | std::ios::trunc);
            if (!out) throw std::runtime_error("cannot create temporary vault file: " + temp.string());
            out.write(output.data(), static_cast<std::streamsize>(output.size()));
            out.flush();
            if (!out) { out.close(); fs::remove(temp, ec); throw std::runtime_error("failed writing vault data"); }
        }
#ifdef __unix__
        ::chmod(temp.c_str(), S_IRUSR | S_IWUSR);
#endif
        fs::rename(temp, path_, ec);
        if (ec) {
            fs::remove(temp);
            throw std::runtime_error("cannot replace vault file: " + ec.message());
        }
#ifdef __unix__
        ::chmod(path_.c_str(), S_IRUSR | S_IWUSR);
#endif
    }

private:
    fs::path path_;
    std::vector<Entry> entries_;
};

static bool same_login(const Entry& a, const Entry& b) {
    return a.url == b.url && a.username == b.username && a.password == b.password;
}

static std::pair<std::size_t, std::size_t> merge_entries(std::vector<Entry>& target, const std::vector<Entry>& incoming) {
    std::size_t added = 0, duplicates = 0;
    for (const auto& item : incoming) {
        auto it = std::find_if(target.begin(), target.end(), [&](const Entry& current) { return same_login(current, item); });
        if (it != target.end()) { ++duplicates; continue; }
        target.push_back(item); ++added;
    }
    return {added, duplicates};
}

static std::vector<Entry> import_file(const fs::path& path, std::size_t& encrypted_skips) {
    std::string text = read_text_file(path);
    std::string ext = path.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (ext == ".csv") return import_csv_text(text);
    if (ext == ".json") {
        Json root = JsonParser(text).parse();
        std::vector<Entry> found;
        collect_json_entries(root, found, encrypted_skips);
        if (found.empty() && encrypted_skips > 0) {
            throw std::runtime_error("this JSON contains Firefox-style encrypted credentials. LamerVault does not decrypt browser profile databases; export passwords to CSV from Firefox instead");
        }
        if (found.empty()) throw std::runtime_error("no recognizable plaintext password records found in JSON");
        return found;
    }
    throw std::runtime_error("unsupported file type; choose a .csv or .json file");
}

static std::string trim(std::string s) {
    auto not_space = [](unsigned char c) { return !std::isspace(c); };
    s.erase(s.begin(), std::find_if(s.begin(), s.end(), not_space));
    s.erase(std::find_if(s.rbegin(), s.rend(), not_space).base(), s.end());
    return s;
}

static std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

static std::string prompt(const std::string& label, const std::string& current = {}) {
    if (current.empty()) std::cout << label;
    else std::cout << label << " [" << current << "]";
    std::cout << ": " << std::flush;
    std::string value;
    std::getline(std::cin, value);
    if (value.empty() && !current.empty()) return current;
    return value;
}

static std::string prompt_secret(const std::string& label, bool allow_empty = false) {
    std::cout << label << ": " << std::flush;
    std::string value;
#ifdef __unix__
    if (::isatty(STDIN_FILENO)) {
        termios old_settings{};
        if (::tcgetattr(STDIN_FILENO, &old_settings) == 0) {
            termios new_settings = old_settings;
            new_settings.c_lflag &= static_cast<tcflag_t>(~ECHO);
            if (::tcsetattr(STDIN_FILENO, TCSAFLUSH, &new_settings) == 0) {
                std::getline(std::cin, value);
                ::tcsetattr(STDIN_FILENO, TCSAFLUSH, &old_settings);
                std::cout << '\n';
            } else std::getline(std::cin, value);
        } else std::getline(std::cin, value);
    } else std::getline(std::cin, value);
#else
    std::getline(std::cin, value);
#endif
    if (!allow_empty && value.empty()) std::cout << "(empty password entered)\n";
    return value;
}

static std::optional<std::size_t> choose_entry(const std::vector<Entry>& entries, const std::string& prompt_text = "Entry number (0 cancels)") {
    if (entries.empty()) { std::cout << "Vault is empty.\n"; return std::nullopt; }
    std::string raw = prompt(prompt_text);
    if (raw == "0" || raw.empty()) return std::nullopt;
    try {
        std::size_t used = 0;
        unsigned long long n = std::stoull(raw, &used);
        if (used != raw.size() || n == 0 || n > entries.size()) throw std::invalid_argument("range");
        return static_cast<std::size_t>(n - 1);
    } catch (...) {
        std::cout << "Invalid entry number.\n";
        return std::nullopt;
    }
}

static void print_summary(const std::vector<Entry>& entries, const std::vector<std::size_t>* indexes = nullptr) {
    if (entries.empty() || (indexes && indexes->empty())) { std::cout << "No matching entries.\n"; return; }
    auto show = [&](std::size_t idx, std::size_t display) {
        const auto& e = entries[idx];
        std::cout << std::setw(4) << display << "  " << (e.title.empty() ? "(untitled)" : e.title) << "\n";
        std::cout << "      " << (e.username.empty() ? "(no username)" : e.username) << "  |  " << (e.url.empty() ? "(no URL)" : e.url) << "\n";
    };
    std::size_t display = 1;
    if (indexes) for (std::size_t idx : *indexes) show(idx, display++);
    else for (std::size_t idx = 0; idx < entries.size(); ++idx) show(idx, display++);
}

static void add_entry(Vault& vault) {
    Entry e;
    e.title = prompt("Site / account label");
    e.url = prompt("Website URL");
    e.username = prompt("Username / email");
    e.password = prompt_secret("Password");
    e.notes = prompt("Notes (optional)");
    if (e.title.empty()) e.title = !e.url.empty() ? e.url : (!e.username.empty() ? e.username : "Untitled login");
    vault.entries().push_back(std::move(e));
    vault.save();
    std::cout << "Entry saved.\n";
}

static void edit_entry(Vault& vault) {
    print_summary(vault.entries());
    auto index = choose_entry(vault.entries(), "Edit which entry (0 cancels)");
    if (!index) return;
    Entry& e = vault.entries()[*index];
    std::cout << "Press Enter to keep an existing value.\n";
    e.title = prompt("Site / account label", e.title);
    e.url = prompt("Website URL", e.url);
    e.username = prompt("Username / email", e.username);
    std::string new_password = prompt_secret("New password (Enter keeps current)", true);
    if (!new_password.empty()) e.password = std::move(new_password);
    e.notes = prompt("Notes", e.notes);
    vault.save();
    std::cout << "Entry updated.\n";
}

static void reveal_entry(const std::vector<Entry>& entries) {
    print_summary(entries);
    auto index = choose_entry(entries, "Reveal which password (0 cancels)");
    if (!index) return;
    const auto& e = entries[*index];
    std::cout << "\n" << e.title << "\n"
              << "URL:      " << e.url << "\n"
              << "Username: " << e.username << "\n"
              << "Password: " << e.password << "\n"
              << "Notes:    " << e.notes << "\n\n";
}

static void search_entries(const std::vector<Entry>& entries) {
    std::string query = lower(trim(prompt("Search label, URL, username or notes")));
    if (query.empty()) return;
    std::vector<std::size_t> matches;
    for (std::size_t i = 0; i < entries.size(); ++i) {
        const auto& e = entries[i];
        std::string haystack = lower(e.title + "\n" + e.url + "\n" + e.username + "\n" + e.notes);
        if (haystack.find(query) != std::string::npos) matches.push_back(i);
    }
    print_summary(entries, &matches);
}

static void delete_entry(Vault& vault) {
    print_summary(vault.entries());
    auto index = choose_entry(vault.entries(), "Delete which entry (0 cancels)");
    if (!index) return;
    const auto& e = vault.entries()[*index];
    std::cout << "Delete '" << e.title << "' for '" << e.username << "'? Type DELETE to confirm: " << std::flush;
    std::string confirmation;
    std::getline(std::cin, confirmation);
    if (confirmation != "DELETE") { std::cout << "Cancelled.\n"; return; }
    vault.entries().erase(vault.entries().begin() + static_cast<std::ptrdiff_t>(*index));
    vault.save();
    std::cout << "Entry deleted.\n";
}

static std::string csv_quote(std::string_view s) {
    bool quote = s.find_first_of(",\"\r\n") != std::string_view::npos;
    std::string out;
    if (quote) out.push_back('"');
    for (char c : s) { if (c == '"') out.push_back('"'); out.push_back(c); }
    if (quote) out.push_back('"');
    return out;
}

static void export_csv(const Vault& vault) {
    std::cout << "WARNING: CSV exports contain passwords in PLAINTEXT. Anyone who gets the CSV can read them.\n";
    std::string answer = prompt("Type EXPORT to continue");
    if (answer != "EXPORT") { std::cout << "Export cancelled.\n"; return; }
    fs::path path = prompt("Output CSV path");
    if (path.empty()) { std::cout << "No path supplied.\n"; return; }
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) throw std::runtime_error("cannot create export file: " + path.string());
    out << "name,url,username,password,notes\r\n";
    for (const auto& e : vault.entries()) {
        out << csv_quote(e.title) << ',' << csv_quote(e.url) << ',' << csv_quote(e.username) << ','
            << csv_quote(e.password) << ',' << csv_quote(e.notes) << "\r\n";
    }
    out.flush();
    if (!out) throw std::runtime_error("failed writing CSV export");
    out.close();
#ifdef __unix__
    ::chmod(path.c_str(), S_IRUSR | S_IWUSR);
#endif
    std::cout << "Plaintext CSV exported to " << path << "\n";
}

static void import_into_vault(Vault& vault, const fs::path& path) {
    std::size_t encrypted_skips = 0;
    auto incoming = import_file(path, encrypted_skips);
    auto [added, duplicates] = merge_entries(vault.entries(), incoming);
    vault.save();
    std::cout << "Imported " << added << " new login(s); skipped " << duplicates << " duplicate(s).\n";
    if (encrypted_skips) std::cout << "Skipped " << encrypted_skips << " encrypted browser record(s). Export those passwords as CSV from the browser.\n";
}

static void show_menu(const Vault& vault) {
    std::cout << "\n==============================================\n"
              << "  " << APP_NAME << " v" << APP_VERSION << "\n"
              << "  Entries: " << vault.entries().size() << "\n"
              << "  Vault: " << vault.path().string() << "\n"
              << "==============================================\n"
              << "  1. List entries\n"
              << "  2. Search entries\n"
              << "  3. Add entry\n"
              << "  4. Reveal password / details\n"
              << "  5. Import browser CSV / JSON\n"
              << "  6. Edit entry\n"
              << "  7. Delete entry\n"
              << "  8. Export CSV (plaintext warning)\n"
              << "  0. Exit\n"
              << "----------------------------------------------\n";
}

static fs::path executable_directory(const char* argv0) {
#ifdef __linux__
    std::array<char, 4096> buffer{};
    ssize_t n = ::readlink("/proc/self/exe", buffer.data(), buffer.size() - 1);
    if (n > 0) return fs::path(std::string(buffer.data(), static_cast<std::size_t>(n))).parent_path();
#endif
    std::error_code ec;
    fs::path p = fs::absolute(argv0, ec);
    if (!ec) return p.parent_path();
    return fs::current_path();
}

static void print_help(const char* argv0) {
    std::cout << APP_NAME << " " << APP_VERSION << "\n"
              << "A portable, obfuscation-only password vault. No master password and no encryption.\n\n"
              << "Usage: " << argv0 << " [options]\n\n"
              << "Options:\n"
              << "  --help, -h          Show this help\n"
              << "  --version           Show version\n"
              << "  --vault PATH        Use a specific vault file\n"
              << "  --import FILE       Import a .csv or .json file, then exit\n"
              << "  --list              List entries without revealing passwords\n"
              << "  --self-test         Run built-in format/obfuscation checks\n\n"
              << "Default vault location: lamervault.dat beside this executable.\n"
              << "The vault is obfuscated, NOT encrypted. Anyone with the program and file can recover passwords.\n";
}

static void self_test() {
    std::string test = "LamerVault self-test: p@ssword, comma, quote \" and unicode \xE2\x9C\x93";
    std::string encoded = test;
    obfuscate_in_place(encoded);
    if (encoded == test) throw std::runtime_error("obfuscation test failed to transform data");
    obfuscate_in_place(encoded);
    if (encoded != test) throw std::runtime_error("obfuscation round-trip failed");
    Json parsed = JsonParser("{\"logins\":[{\"name\":\"Example\",\"url\":\"https://example.com\",\"username\":\"user\",\"password\":\"p,\\\"w\"}]}").parse();
    std::vector<Entry> got;
    std::size_t skipped = 0;
    collect_json_entries(parsed, got, skipped);
    if (got.size() != 1 || got[0].password != "p,\"w") throw std::runtime_error("JSON import self-test failed");
    auto csv = import_csv_text("name,url,username,password\r\n\"Example, Inc.\",https://example.com,user,\"p,ass\"\r\n");
    if (csv.size() != 1 || csv[0].password != "p,ass" || csv[0].title != "Example, Inc.") throw std::runtime_error("CSV import self-test failed");
    std::cout << "All self-tests passed.\n";
}

int main(int argc, char** argv) {
    try {
        fs::path vault_path = executable_directory(argv[0]) / "lamervault.dat";
        std::optional<fs::path> import_path;
        bool list_only = false;
        bool test_only = false;
        for (int i = 1; i < argc; ++i) {
            std::string arg = argv[i];
            if (arg == "--help" || arg == "-h") { print_help(argv[0]); return 0; }
            else if (arg == "--version") { std::cout << APP_NAME << " " << APP_VERSION << "\n"; return 0; }
            else if (arg == "--vault") {
                if (i + 1 >= argc) throw std::runtime_error("--vault requires a path");
                vault_path = argv[++i];
            } else if (arg == "--import") {
                if (i + 1 >= argc) throw std::runtime_error("--import requires a file path");
                import_path = argv[++i];
            } else if (arg == "--list") list_only = true;
            else if (arg == "--self-test") test_only = true;
            else throw std::runtime_error("unknown option: " + arg + " (use --help)");
        }

        if (test_only) { self_test(); return 0; }

        Vault vault(vault_path);
        vault.load();

        if (import_path) {
            import_into_vault(vault, *import_path);
            return 0;
        }
        if (list_only) {
            std::cout << "Vault: " << vault.path() << "\n";
            print_summary(vault.entries());
            return 0;
        }

        std::cout << "NOTE: This vault is obfuscated, NOT encrypted. No master password is used.\n"
                  << "Keep physical control of the thumbdrive. Anyone with the vault file can recover its contents.\n";
#ifdef __unix__
        if (::isatty(STDIN_FILENO)) std::cout << "Password entry is hidden while typing.\n";
#endif
        while (true) {
            show_menu(vault);
            std::string choice;
            std::cout << "Select: " << std::flush;
            if (!std::getline(std::cin, choice)) break;
            try {
                if (choice == "1") print_summary(vault.entries());
                else if (choice == "2") search_entries(vault.entries());
                else if (choice == "3") add_entry(vault);
                else if (choice == "4") reveal_entry(vault.entries());
                else if (choice == "5") {
                    std::string file = prompt("Path to browser .csv or .json export");
                    if (!file.empty()) import_into_vault(vault, file);
                }
                else if (choice == "6") edit_entry(vault);
                else if (choice == "7") delete_entry(vault);
                else if (choice == "8") export_csv(vault);
                else if (choice == "0") { std::cout << "Vault closed.\n"; break; }
                else std::cout << "Unknown selection.\n";
            } catch (const std::exception& e) {
                std::cerr << "Operation failed: " << e.what() << "\n";
            }
        }
        return 0;
    } catch (const std::exception& e) {
        std::cerr << APP_NAME << " error: " << e.what() << "\n";
        return 1;
    }
}
