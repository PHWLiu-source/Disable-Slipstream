// No Catch-Up: switches off rubber banding in GTA VI races (game build 1.0.2.1).
// Taken from Formula GTA (https://github.com/pancakeofwallst/formulagta) and cut
// down to that one feature, 2027-01-01. GNU GPL, version 3 or later.
#include "inline_detour.hpp"
#include "race_ai/probe/build_identity.hpp"

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

using race_ai::probe::InlineDetour;
using race_ai::probe::PeEvidence;

namespace {

// The game function that applies catch-up to the racers. Skipping it is what
// Formula GTA's "Disable catch-up" switch does.
constexpr std::uint64_t kConfigConsumerRva = 0x01751B20u;
constexpr std::uint8_t kConfigConsumerPrologue[8] = {
    0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54};

HMODULE g_module = nullptr;
// Never destroyed: the game's code leads into it until the process ends.
InlineDetour* g_detour = nullptr;

bool ReadProcessBlock(std::uint64_t address, void* out, std::size_t size) {
  SIZE_T read = 0;
  return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(address),
                           out, size, &read) != FALSE && read == size;
}

bool ReadLivePe(std::uint64_t base, PeEvidence* evidence) {
  std::uint8_t dos[0x40];
  if (!ReadProcessBlock(base, dos, sizeof(dos)) || dos[0] != 'M' || dos[1] != 'Z') {
    return false;
  }
  std::uint32_t pe_offset = 0;
  std::memcpy(&pe_offset, dos + 0x3c, 4);
  std::uint8_t nt[24];
  if (!ReadProcessBlock(base + pe_offset, nt, sizeof(nt)) ||
      nt[0] != 'P' || nt[1] != 'E' || nt[2] != 0 || nt[3] != 0) {
    return false;
  }
  const std::uint64_t optional = base + pe_offset + 24;
  // As far as the debug directory, the seventh of those behind the first 112 bytes.
  std::uint8_t fields[112 + 7 * 8];
  if (!ReadProcessBlock(optional, fields, sizeof(fields))) {
    return false;
  }
  if (fields[0] != 0x0b || fields[1] != 0x02) {
    return false;
  }
  PeEvidence result;
  std::memcpy(&result.image_size, fields + 56, 4);
  std::uint32_t directories = 0;
  std::uint32_t debug_rva = 0;
  std::uint32_t debug_size = 0;
  std::memcpy(&directories, fields + 108, 4);
  if (directories > 6) {
    std::memcpy(&debug_rva, fields + 112 + 6 * 8, 4);
    std::memcpy(&debug_size, fields + 112 + 6 * 8 + 4, 4);
  }
  for (std::uint32_t offset = 0; debug_rva != 0 && offset + 28 <= debug_size &&
                                offset < 28 * 16;
       offset += 28) {
    std::uint8_t entry[28];
    if (!ReadProcessBlock(base + debug_rva + offset, entry, sizeof(entry))) {
      break;
    }
    std::uint32_t type = 0;
    std::uint32_t cv_rva = 0;
    std::memcpy(&type, entry + 12, 4);
    std::memcpy(&cv_rva, entry + 20, 4);
    if (type != 2 || cv_rva == 0) {
      continue;
    }
    std::uint8_t cv[24];
    if (!ReadProcessBlock(base + cv_rva, cv, sizeof(cv)) || cv[0] != 'R' ||
        cv[1] != 'S' || cv[2] != 'D' || cv[3] != 'S') {
      continue;
    }
    result.has_code_view = true;
    std::memcpy(result.code_view_guid, cv + 4, 16);
    std::memcpy(&result.code_view_age, cv + 20, 4);
    break;
  }
  *evidence = result;
  return true;
}


// A launcher may map the game without listing it as a module, so look through
// all of memory for the image of the build this is made for.
std::uint64_t FindGame() {
  SYSTEM_INFO system{};
  GetNativeSystemInfo(&system);
  const auto maximum =
      reinterpret_cast<std::uint64_t>(system.lpMaximumApplicationAddress);
  std::uint64_t address = 0x10000;
  while (address < maximum) {
    MEMORY_BASIC_INFORMATION memory{};
    if (VirtualQuery(reinterpret_cast<const void*>(address), &memory,
                     sizeof(memory)) == 0) {
      break;
    }
    const auto base = reinterpret_cast<std::uint64_t>(memory.BaseAddress);
    PeEvidence evidence;
    if (memory.State == MEM_COMMIT && base == reinterpret_cast<std::uint64_t>(
            memory.AllocationBase) &&
        (memory.Protect & (PAGE_NOACCESS | PAGE_GUARD)) == 0 &&
        ReadLivePe(base, &evidence) &&
        race_ai::probe::IsExpectedBuild(evidence)) {
      return base;
    }
    address = base + memory.RegionSize;
  }
  return 0;
}

// One line in no_catchup.log beside the DLL, to see whether it worked.
void Say(const std::string& text) {
  wchar_t path[MAX_PATH + 32] = {};
  const DWORD size = GetModuleFileNameW(g_module, path, MAX_PATH);
  if (size == 0 || size >= MAX_PATH) return;
  wchar_t* slash = wcsrchr(path, L'\\');
  if (slash == nullptr) return;
  wcscpy(slash + 1, L"no_catchup.log");
  const HANDLE file = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                                  CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file == INVALID_HANDLE_VALUE) return;
  const std::string line = text + "\r\n";
  DWORD written = 0;
  WriteFile(file, line.data(), static_cast<DWORD>(line.size()), &written, nullptr);
  CloseHandle(file);
}

// How often the game has tried to run the skipped function.
volatile LONG g_skipped = 0;

void Count(void*, void*, void*) { InterlockedIncrement(&g_skipped); }

DWORD WINAPI Worker(void*) {
  Sleep(250);
  Say("waiting for game build 1.0.2.1");
  std::string error;
  // The game may take a while to be unpacked in memory, so keep trying.
  for (;;) {
    const std::uint64_t base = FindGame();
    if (base != 0) {
      if (g_detour->Install(
              reinterpret_cast<void*>(base + kConfigConsumerRva),
              kConfigConsumerPrologue, sizeof(kConfigConsumerPrologue),
              sizeof(kConfigConsumerPrologue), &Count, &error)) {
        g_detour->SetBypassOriginal(true);
        Say("catch-up is OFF, skipped 0 times so far");
        // Keep the number in the log up to date, to see whether it matters.
        LONG shown = 0;
        for (;;) {
          Sleep(5000);
          const LONG now = InterlockedCompareExchange(&g_skipped, 0, 0);
          if (now == shown) continue;
          shown = now;
          Say("catch-up is OFF, skipped " + std::to_string(now) +
              " times so far");
        }
      }
      Say("not hooked yet: " + error);
    }
    Sleep(2000);
  }
}

}  // namespace

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID) {
  if (reason == DLL_PROCESS_ATTACH) {
    DisableThreadLibraryCalls(module);
    g_module = module;
    HMODULE pinned = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                           GET_MODULE_HANDLE_EX_FLAG_PIN,
                       reinterpret_cast<LPCWSTR>(module), &pinned);
    g_detour = new InlineDetour();
    const HANDLE worker = CreateThread(nullptr, 0, &Worker, nullptr, 0, nullptr);
    if (worker != nullptr) CloseHandle(worker);
  }
  return TRUE;
}
