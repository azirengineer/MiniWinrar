// TestTask - unit tests for the MiniWinrar command line program.
//
// ONE TEST = ONE ROW of the table kTests below: the arguments given to MiniWinrar, the exit code we expect,
// and a text we expect in the output. To add a test, add a row.
//
// Usage:
//   TestTask                              run all tests
//   TestTask list                         show the tests and their numbers
//   TestTask <number>                     run one test and show what MiniWinrar printed
//   TestTask check <exit> <arguments...>  try your own arguments, e.g.  TestTask check 1 keys abc
//
// MiniWinrar.exe must be in the same folder as TestTask.exe. Exit code: 0 passed, 1 failed.
//
// All work happens in a new folder under %TEMP% with its own key store, so real keys are not touched.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#include <windows.h>

namespace
{

/// One unit test.
struct TestCase
{
    const char* arguments;  ///< Typed after "MiniWinrar". {key} is replaced by the ID of the key made by keygen.
    int exitCode;           ///< Expected exit code.
    const char* text;       ///< Text that must appear in the output; "" = do not check.
    const char* file;       ///< File that must exist afterwards; "" = do not check.
    const char* sameAs;     ///< `file` must have the content and modification time of this one; "" = do not check.
    const char* needs;      ///< Compression the row needs ("deflate", "lzma"); left out = always run. Rows whose
                            ///< compression is not in this MiniWinrar build (see "MiniWinrar version") are skipped.
};

// Tests run from top to bottom; later rows use the key and the files made by earlier rows.
// Files that exist before the first test: note.txt, data\a.txt, and the empty folders export, beside.
// damaged.mwr is a copy of note.txt.mwr with one bit changed, made just before the row that uses it.
//
// clang-format off
const TestCase kTests[] = {
    // arguments                                          exit  text               file                      sameAs
    {"help",                                                 0, "Exit codes:",     "", ""},
    {"version",                                              0, "SymAlgo",         "", ""},
    {"version",                                              0, "lzma",            "", "", "lzma"},
    {"",                                                     1, "Missing command", "", ""},
    {"abc",                                                  1, "Unknown command", "", ""},
    {"keys list --abc",                                      1, "Unknown option",  "", ""},
    {"keygen --name",                                        1, "Missing value",   "", ""},

    {"keys list",                                            0, "(empty)",         "", ""},
    {"keygen --name alice",                                  0, "Key ID: ",        "", ""},
    {"keys list",                                            0, "pair",            "", ""},
    {"keys export {key} --out export",                       0, "exported",        "export\\{key}.pub.pem", ""},
    {"keys import export\\{key}.pub.pem --keystore pubonly", 0, "imported",        "", ""},
    {"keys list --keystore pubonly",                         0, "public",          "", ""},

    {"encrypt note.txt --key {key}",                         0, "Encrypted:",      "note.txt.mwr", ""},
    {"info note.txt.mwr",                                    0, "MINIWRAR",        "", ""},
    {"info note.txt.mwr",                                    0, "raw DEFLATE",     "", "", "deflate"},
    {"info note.txt.mwr --verbose",                          0, "mtime",           "", ""},
    {"decrypt note.txt.mwr --out out",                       0, "Decrypted:",      "out\\note.txt", "note.txt"},
    {"decrypt note.txt.mwr --out out",                       5, "",                "", ""},
    {"decrypt note.txt.mwr --out out --overwrite",           0, "Decrypted:",      "out\\note.txt", "note.txt"},
    {"encrypt note.txt --key {key} --out beside\\copy.mwr",  0, "Encrypted:",      "beside\\copy.mwr", ""},
    {"decrypt beside\\copy.mwr",                             0, "Decrypted:",      "beside\\note.txt", "note.txt"},

    {"encrypt data --key {key} --compression none",          0, "Encrypted:",      "data.mwr", ""},
    {"decrypt data.mwr --out out",                           0, "Decrypted:",      "out\\data\\a.txt", "data\\a.txt"},
    {"encrypt data --key {key} --compression deflate --out data-deflate.mwr",
                                                             0, "Encrypted:",      "data-deflate.mwr", "", "deflate"},
    {"info data-deflate.mwr",                                0, "raw DEFLATE",     "", "", "deflate"},
    {"decrypt data-deflate.mwr --out outdeflate",            0, "Decrypted:",      "outdeflate\\data\\a.txt", "data\\a.txt", "deflate"},
    {"encrypt data --key {key} --compression lzma --out data-lzma.mwr",
                                                             0, "Encrypted:",      "data-lzma.mwr", "", "lzma"},
    {"info data-lzma.mwr",                                   0, "LZMA2",           "", "", "lzma"},
    {"decrypt data-lzma.mwr --out outlzma",                  0, "Decrypted:",      "outlzma\\data\\a.txt", "data\\a.txt", "lzma"},

    {"decrypt note.txt.mwr --out nokey --keystore pubonly",  3, "",                "", ""},
    {"decrypt damaged.mwr --out bad",                        4, "",                "", ""},
    {"info note.txt",                                        2, "",                "", ""},
    {"info missing.mwr",                                     3, "",                "", ""},
    {"encrypt note.txt",                                     1, "Usage:",          "", ""},
    {"encrypt note.txt --key 1234",                          1, "Invalid key ID",  "", ""},
    {"encrypt note.txt --key {key} --compression zip",       1, "Unknown compression", "", ""},

    {"keys delete {key}",                                    0, "Cancelled",       "", ""},
    {"keys delete {key} --yes",                              0, "Deleted key",     "", ""},
    {"keys list",                                            0, "(empty)",         "", ""},
};
// clang-format on

const int kTestCount = static_cast<int>(sizeof(kTests) / sizeof(kTests[0]));

/// Result of one MiniWinrar run.
struct RunResult
{
    int exitCode;        ///< Process exit code; -1 if the program could not be started.
    std::string output;  ///< Everything printed to stdout and stderr (UTF-8).
};

std::wstring g_mwr;   ///< Full path of the program under test.
std::string g_keyId;  ///< ID of the key made by the keygen test; replaces {key}.

// ---------------------------------------------------------------------------------- run a program

/// @brief Runs "MiniWinrar <arguments>" in the current folder and waits for it to finish.
///
/// A "pipe" is an in-memory channel: the child process writes into one end, we read the other.
/// stdin is connected to NUL (the empty device), so a "(y/N)" question is answered with "no".
RunResult RunMwr(const std::wstring& arguments)
{
    RunResult result;
    result.exitCode = -1;
    std::wstring commandLine = L"\"" + g_mwr + L"\" " + arguments;

    SECURITY_ATTRIBUTES inherit = {};
    inherit.nLength = sizeof(inherit);
    inherit.bInheritHandle = TRUE;  // the child process may use these handles

    HANDLE readEnd = nullptr;
    HANDLE writeEnd = nullptr;
    if (!CreatePipe(&readEnd, &writeEnd, &inherit, 0))
    {
        return result;
    }
    SetHandleInformation(readEnd, HANDLE_FLAG_INHERIT, 0);
    HANDLE input = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ, &inherit, OPEN_EXISTING, 0, nullptr);

    STARTUPINFOW startup = {};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = input;
    startup.hStdOutput = writeEnd;
    startup.hStdError = writeEnd;

    PROCESS_INFORMATION process = {};
    const BOOL started = CreateProcessW(nullptr, &commandLine[0], nullptr, nullptr, TRUE, 0, nullptr, nullptr,
                                        &startup, &process);
    // Close our copy of the write end, otherwise ReadFile below never reaches the end.
    CloseHandle(writeEnd);
    CloseHandle(input);

    if (started)
    {
        char buffer[4096];
        DWORD count = 0;
        while (ReadFile(readEnd, buffer, sizeof(buffer), &count, nullptr) && count > 0)
        {
            result.output.append(buffer, count);
        }
        WaitForSingleObject(process.hProcess, INFINITE);
        DWORD code = 0;
        if (GetExitCodeProcess(process.hProcess, &code))
        {
            result.exitCode = static_cast<int>(code);
        }
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
    CloseHandle(readEnd);
    return result;
}

// ------------------------------------------------------------------------------------------ files

bool WriteBytes(const std::wstring& path, const std::string& data)
{
    std::ofstream file(path.c_str(), std::ios::binary | std::ios::trunc);
    file.write(data.data(), static_cast<std::streamsize>(data.size()));
    return file.good();
}

bool ReadBytes(const std::wstring& path, std::string& data)
{
    std::ifstream file(path.c_str(), std::ios::binary);
    if (!file)
    {
        return false;
    }
    data.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    return true;
}

/// @return true if the file exists and holds exactly `expected`.
bool HasContent(const std::wstring& path, const std::string& expected)
{
    std::string data;
    return ReadBytes(path, data) && data == expected;
}

bool Exists(const std::wstring& path)
{
    return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

/// @brief Sets the modification time of a file to a fixed moment in the past (2020-01-02 03:04:05 UTC).
bool SetOldWriteTime(const std::wstring& path)
{
    SYSTEMTIME moment = {};
    moment.wYear = 2020;
    moment.wMonth = 1;
    moment.wDay = 2;
    moment.wHour = 3;
    moment.wMinute = 4;
    moment.wSecond = 5;
    FILETIME time = {};
    if (!SystemTimeToFileTime(&moment, &time))
    {
        return false;
    }
    HANDLE file = CreateFileW(path.c_str(), FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE)
    {
        return false;
    }
    const BOOL ok = SetFileTime(file, nullptr, nullptr, &time);
    CloseHandle(file);
    return ok != FALSE;
}

bool SameWriteTime(const std::wstring& first, const std::wstring& second)
{
    WIN32_FILE_ATTRIBUTE_DATA a = {};
    WIN32_FILE_ATTRIBUTE_DATA b = {};
    if (!GetFileAttributesExW(first.c_str(), GetFileExInfoStandard, &a) ||
        !GetFileAttributesExW(second.c_str(), GetFileExInfoStandard, &b))
    {
        return false;
    }
    return CompareFileTime(&a.ftLastWriteTime, &b.ftLastWriteTime) == 0;
}

/// @brief Deletes a folder and everything in it. Used only on the temporary working folder.
void RemoveTree(const std::wstring& folder)
{
    WIN32_FIND_DATAW item = {};
    HANDLE search = FindFirstFileW((folder + L"\\*").c_str(), &item);
    if (search != INVALID_HANDLE_VALUE)
    {
        do
        {
            const std::wstring name = item.cFileName;
            if (name == L"." || name == L"..")
            {
                continue;
            }
            const std::wstring path = folder + L"\\" + name;
            if ((item.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
            {
                RemoveTree(path);
            }
            else
            {
                SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_NORMAL);
                DeleteFileW(path.c_str());
            }
        } while (FindNextFileW(search, &item));
        FindClose(search);
    }
    RemoveDirectoryW(folder.c_str());
}

/// @brief Extracts the key ID printed after "Key ID: ".
std::string ParseKeyId(const std::string& output)
{
    const std::string label = "Key ID: ";
    const size_t start = output.find(label);
    if (start == std::string::npos)
    {
        return std::string();
    }
    const size_t first = start + label.size();
    const size_t last = output.find_first_of("\r\n", first);
    return output.substr(first, last - first);
}

// ------------------------------------------------------------------------------------------ tests

/// @brief Replaces every "{key}" with the generated key ID.
std::string FillKey(std::string text)
{
    const std::string mark = "{key}";
    size_t position = text.find(mark);
    while (position != std::string::npos)
    {
        text.replace(position, mark.size(), g_keyId);
        position = text.find(mark, position + g_keyId.size());
    }
    return text;
}

/// @brief Plain ASCII text to the wide string that Windows functions need.
std::wstring Widen(const std::string& text)
{
    return std::wstring(text.begin(), text.end());
}

/// @brief Copies note.txt.mwr to damaged.mwr and flips one bit in the last byte.
void MakeDamagedCopy()
{
    std::string bytes;
    if (ReadBytes(L"note.txt.mwr", bytes) && !bytes.empty())
    {
        bytes[bytes.size() - 1] = static_cast<char>(bytes[bytes.size() - 1] ^ 1);
        WriteBytes(L"damaged.mwr", bytes);
    }
}

/// @brief Runs one row of the table.
/// @param number   Number shown to the user.
/// @param showAll  true = also print the output of MiniWinrar when the test passes.
/// @return true if every expectation of the row is met.
bool RunCase(int number, const TestCase& test, bool showAll)
{
    const std::string arguments = FillKey(test.arguments);
    if (arguments.find("damaged.mwr") != std::string::npos)
    {
        MakeDamagedCopy();
    }
    const RunResult run = RunMwr(Widen(arguments));
    if (arguments.compare(0, 6, "keygen") == 0 && run.exitCode == 0)
    {
        g_keyId = ParseKeyId(run.output);
    }

    const std::string file = FillKey(test.file);
    std::string problem;
    if (run.exitCode != test.exitCode)
    {
        problem = "wrong exit code";
    }
    else if (run.output.find(FillKey(test.text)) == std::string::npos)
    {
        problem = "text not found in the output";
    }
    else if (!file.empty() && !Exists(Widen(file)))
    {
        problem = "file was not created: " + file;
    }
    else if (test.sameAs[0] != '\0')
    {
        std::string original;
        if (!ReadBytes(Widen(test.sameAs), original) || !HasContent(Widen(file), original))
        {
            problem = "file content differs from " + std::string(test.sameAs);
        }
        else if (!SameWriteTime(Widen(file), Widen(test.sameAs)))
        {
            problem = "modification time was not restored";
        }
    }

    const bool passed = problem.empty();
    std::printf("%2d  %s  MiniWinrar %s\n", number, passed ? "PASS" : "FAIL", arguments.c_str());
    if (!passed || showAll)
    {
        std::printf("      expected: exit %d, text \"%s\"\n", test.exitCode, FillKey(test.text).c_str());
        std::printf("      actual  : exit %d\n", run.exitCode);
        std::printf("----- output of MiniWinrar -----\n%s-------------------------\n", run.output.c_str());
    }
    if (!passed)
    {
        std::printf("      problem : %s\n", problem.c_str());
    }
    return passed;
}

/// @brief Prints the number and arguments of every test.
void ListTests()
{
    for (int i = 0; i < kTestCount; ++i)
    {
        std::printf("%2d  MiniWinrar %-55s expects exit %d\n", i + 1, kTests[i].arguments, kTests[i].exitCode);
    }
}

/// @brief Tells whether this MiniWinrar build has a compression mode, from the brick list of "MiniWinrar version"
///        (a line such as "  Compression 3    lzma: LZMA2 ...").
/// @param[in] name Command-line name of the mode, e.g. "lzma".
bool HasCompression(const std::string& name)
{
    static std::string versionOutput;
    if (versionOutput.empty())
    {
        versionOutput = RunMwr(L"version").output;
    }
    return versionOutput.find(" " + name + ":") != std::string::npos;
}

/// @brief True when the row needs a compression mode this MiniWinrar build does not have.
bool Skipped(const TestCase& test)
{
    return test.needs != nullptr && test.needs[0] != '\0' && !HasCompression(test.needs);
}

/// @brief Runs all tests, or only test `only` (1-based) after silently running the ones before it.
///        Rows that need a compression missing from this build are skipped (MwrCompression.props).
/// @return Process exit code.
int RunTable(int only)
{
    int passed = 0;
    int failed = 0;
    int skipped = 0;
    for (int i = 0; i < kTestCount; ++i)
    {
        const int number = i + 1;
        if (Skipped(kTests[i]))
        {
            if (only == 0 || number == only)
            {
                std::printf("%2d  SKIP  MiniWinrar %s  (no %s in this build)\n", number, FillKey(kTests[i].arguments).c_str(),
                            kTests[i].needs);
                ++skipped;
            }
            if (number == only)
            {
                break;
            }
            continue;
        }
        if (only != 0 && number < only)
        {
            // Earlier rows create the key and files that the chosen row may need.
            const RunResult run = RunMwr(Widen(FillKey(kTests[i].arguments)));
            if (g_keyId.empty())
            {
                g_keyId = ParseKeyId(run.output);
            }
            continue;
        }
        if (RunCase(number, kTests[i], only != 0))
        {
            ++passed;
        }
        else
        {
            ++failed;
        }
        if (only != 0)
        {
            break;
        }
    }
    std::printf("\n%d passed, %d failed, %d skipped\n", passed, failed, skipped);
    return failed == 0 ? 0 : 1;
}

/// @brief "TestTask check <exit> <arguments...>": one test typed by the user. A key is generated
///        first, so {key}, note.txt and the folder data can be used.
int RunUserCheck(int argc, wchar_t* argv[])
{
    g_keyId = ParseKeyId(RunMwr(L"keygen").output);

    std::string arguments;
    for (int i = 3; i < argc; ++i)
    {
        std::string word;
        for (const wchar_t* c = argv[i]; *c != L'\0'; ++c)
        {
            word += static_cast<char>(*c);  // ASCII arguments only
        }
        if (word.find(' ') != std::string::npos)
        {
            word = "\"" + word + "\"";
        }
        arguments += word + " ";
    }

    const TestCase test = {arguments.c_str(), _wtoi(argv[2]), "", "", ""};
    return RunCase(1, test, true) ? 0 : 1;
}

// ------------------------------------------------------------------------------------------ setup

/// @brief Creates the input files used by the table, in the current folder.
bool PrepareFiles()
{
    CreateDirectoryW(L"data", nullptr);
    CreateDirectoryW(L"export", nullptr);
    CreateDirectoryW(L"beside", nullptr);
    return WriteBytes(L"note.txt", std::string(100000, 'A')) && SetOldWriteTime(L"note.txt") &&
           WriteBytes(L"data\\a.txt", "hello") && SetOldWriteTime(L"data\\a.txt");
}

/// @return Folder that contains TestTask.exe, ending with a backslash; empty on failure.
std::wstring ProgramFolder()
{
    wchar_t path[MAX_PATH] = {};
    const DWORD length = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (length == 0 || length >= MAX_PATH)
    {
        return std::wstring();
    }
    const std::wstring full(path, length);
    return full.substr(0, full.find_last_of(L'\\') + 1);
}

}  // namespace

int wmain(int argc, wchar_t* argv[])
{
    SetConsoleOutputCP(CP_UTF8);

    const std::wstring mode = argc > 1 ? argv[1] : L"";
    if (mode == L"list")
    {
        ListTests();
        return 0;
    }
    const bool userCheck = mode == L"check";
    const int only = userCheck ? 0 : _wtoi(mode.c_str());
    if ((userCheck && argc < 3) || (!userCheck && argc > 1 && (only < 1 || only > kTestCount)))
    {
        std::printf("Usage: TestTask [list | <number> | check <exit> <arguments...>]\n");
        return 1;
    }

    g_mwr = ProgramFolder() + L"MiniWinrar.exe";
    if (!Exists(g_mwr))
    {
        std::printf("MiniWinrar.exe not found next to TestTask.exe. Build MiniWinrar first.\n");
        return 1;
    }

    wchar_t temp[MAX_PATH] = {};
    if (GetTempPathW(MAX_PATH, temp) == 0)
    {
        std::printf("Cannot find the temporary folder\n");
        return 1;
    }
    const std::wstring work = std::wstring(temp) + L"TestTask_" + std::to_wstring(GetCurrentProcessId());
    if (!CreateDirectoryW(work.c_str(), nullptr) || !SetCurrentDirectoryW(work.c_str()))
    {
        std::printf("Cannot create the working folder\n");
        return 1;
    }
    // MiniWinrar inherits this variable, so the arguments in the table do not need --keystore.
    SetEnvironmentVariableW(L"MWR_KEYSTORE", L"keystore");

    int exitCode = 1;
    if (!PrepareFiles())
    {
        std::printf("Cannot create the input files\n");
    }
    else if (userCheck)
    {
        exitCode = RunUserCheck(argc, argv);
    }
    else
    {
        exitCode = RunTable(only);
    }

    SetCurrentDirectoryW(temp);  // a folder cannot be removed while it is the current one
    RemoveTree(work);
    return exitCode;
}
