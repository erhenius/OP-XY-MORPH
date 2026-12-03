// Redirect just the four stock stdio entry points to files in the test's
// temporary working directory. Failure injection happens at the file boundary.
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
namespace disk {
using Bytes = std::vector<unsigned char>;
enum class Fault { None, DenyRead, LostRead, ShortWrite, BadClose, BadReadback };
Fault fault;
std::string target;
bool writing, wrote, lose_stream;
u32 opens;
void* open(const char* path, const char* mode) {
    std::string name(path);
    require(name.size() == 23 && name.compare(0, 16, "/fat32/morph-ab-") == 0 &&
            name.compare(19, 4, ".mab") == 0 && name[16] >= '0' && name[16] <= '1' &&
            name[17] >= '0' && name[17] <= '9' && name.substr(16, 2) >= "01" &&
            name.substr(16, 2) <= "16" && (name[18] == 'a' || name[18] == 'b'),
            "Adapter requested a path outside the legacy bank");
    ++opens;
    name = name.substr(7);
    writing = mode[0] != 'r';
    lose_stream = !writing && fault == Fault::LostRead && name == target;
    if (lose_stream) fault = Fault::None;
    if (!writing && fault == Fault::DenyRead && name == target) return nullptr;
    return std::fopen(name.c_str(), mode);
}
u32 read(void* data, u32 size, u32 n, void* stream) {
    if (lose_stream) return 0;
    u32 count = std::fread(data, size, n, static_cast<std::FILE*>(stream));
    if (fault == Fault::BadReadback && wrote && count) {
        static_cast<unsigned char*>(data)[0] ^= 1;
        fault = Fault::None;
    }
    return count;
}
u32 write(const void* data, u32 size, u32 n, void* stream) {
    wrote = true;
    if (fault == Fault::ShortWrite) n /= 2;
    return std::fwrite(data, size, n, static_cast<std::FILE*>(stream));
}
int close(void* stream) {
    int status = std::fclose(static_cast<std::FILE*>(stream));
    return fault == Fault::BadClose && writing && wrote ? -1 : status;
}
opxy::platform::Address address(opxy::platform::Address addr) {
    using opxy::platform::Address;
    switch (addr) {
    case 0x8fed0348: return reinterpret_cast<Address>(&open);
    case 0x8fed05bc: return reinterpret_cast<Address>(&read);
    case 0x8fed0780: return reinterpret_cast<Address>(&write);
    case 0x8fed00ae: return reinterpret_cast<Address>(&close);
    default: return 0;
    }
}
Bytes contents(const char* path) {
    std::ifstream in(path, std::ios::binary);
    require(in.good(), "Missing expected preset file");
    return Bytes(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}
void put(const char* path, const Bytes& bytes) {
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    out.close();
    require(out.good(), "Could not install fixture");
}
} // namespace disk
