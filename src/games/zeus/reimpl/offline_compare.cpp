// The offline comparison for Zeus.exe 2.1.4.0 (core/reimpl/offline), its main: every registration of this build
// (replaced_list.h) against the exe's own machine code, on the inputs of offline_inputs.cpp.
// Run it with your own Zeus.exe (it checks the SHA-256 below and reads the file only); --self-test needs no exe.
#include "core/diag/autorun.h"
#include "core/reimpl/offline/offline.h"
#include "games/zeus/reimpl/offline_inputs.h"
#include "games/zeus/reimpl/replaced_list.h"

// The parts of the DLL core/reimpl links to that this program does not use.
namespace core::output { // core/platform/exe_identity
void SetNoticeFromFirstFrame(const char *, unsigned) {}
} // namespace core::output
namespace core::diag::autorun { // the script's side of the parameter scan
void SetScanHooks(const ScanHooks &) {}
} // namespace core::diag::autorun
extern "C" const wchar_t *core_files_folder(void) // core/platform/files (only the real Attach uses it)
{
    return L".\\";
}

int main()
{
    static const core::reimpl::Replaced *const kList[] = {ZEUS_REPLACED_FUNCTIONS};
    const core::reimpl::offline::Game game{
        "zeus",
        "382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57",
        kList,
        static_cast<int>(sizeof kList / sizeof kList[0]),
        zeus::reimpl::offline::kInputs,
        zeus::reimpl::offline::kInputCount,
        zeus::reimpl::offline::kCalleeArgs,
        zeus::reimpl::offline::kCalleeArgCount,
        zeus::reimpl::offline::kStackAddresses,
        zeus::reimpl::offline::kStackAddressCount,
        zeus::reimpl::offline::kObjects,
        zeus::reimpl::offline::kObjectCount,
        zeus::reimpl::offline::kBufferArgs,
        zeus::reimpl::offline::kBufferArgCount,
        zeus::reimpl::offline::kEndsDomain,
        zeus::reimpl::offline::kEndsDomainCount,
        zeus::reimpl::offline::kUnreachedMarks,
        zeus::reimpl::offline::kUnreachedMarkCount,
        zeus::reimpl::offline::kPairedArgs,
        zeus::reimpl::offline::kPairedArgCount,
        zeus::reimpl::offline::kArgEntries,
        zeus::reimpl::offline::kArgEntryCount,
    };
    return core::reimpl::offline::Main(game);
}
