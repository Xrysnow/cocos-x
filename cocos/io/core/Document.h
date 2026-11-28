#pragma once

#include "io/core/Stream.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace cc {
/** Terminal outcome delivered to a picker or transfer callback. */
enum class DialogStatus { Ok, Cancelled, Error };
/** Distinguishes cancellation requested by the user or by application code. */
enum class CancelReason { None, User, Caller };
/** Whether cancellation was accepted, arrived after handoff, or found a finished request. */
enum class CancelResult { Accepted, TooLate, AlreadyFinished };
/** Portable category for picker, provider and transfer errors. */
enum class DialogErrorCode {
    None, InvalidArgument, WrongThread, NotInitialized, Busy, Unavailable, UnsupportedFeature,
    ParentClosed, PermissionDenied, NotFound, InvalidResult, EncodingError, IoError,
    LimitExceeded, Timeout, OutOfMemory, BackendError
};
/** Whether the handle identifies a file or a directory. */
enum class DocumentKind { File, Directory };
/** Provider namespace backing a document handle. */
enum class LocationKind { LocalFile, AndroidDocument, AppleDocument };
/** Operations the handle can attempt. Providers can still deny or revoke access. */
struct DocumentAccessHints {
    bool read = false, listChildren = false, createChild = false;
};
/** External write outcome. Inspect the destination before retrying a partial or unknown write. */
enum class ExternalEffect { None, Committed, PartialPossible, Unknown };
/** Portable error code plus provider-specific details when available. */
struct FileDialogError {
    DialogErrorCode code = DialogErrorCode::None;
    std::string message, nativeDomain;
    int64_t nativeCode = 0;
    explicit operator bool() const { return code != DialogErrorCode::None; }
};
namespace dialog { class DocumentProvider; struct Documents; }
/** Copyable reference retaining its provider grant. Keep the handle while accessing the selection. */
class CC_DLL DocumentHandle {
public:
    DocumentHandle() = default;
    explicit operator bool() const { return bool(_provider); }
    /** Return the kind of the selected item. */
    DocumentKind kind() const;
    /** Identify the provider backing this item. */
    LocationKind locationKind() const;
    /** Return the provider's display name for UI. */
    std::string displayName() const;
    /** Return the MIME type supplied by the provider, when known. */
    std::string mimeType() const;
    /** Return the known byte size, or an empty optional when unavailable. */
    std::optional<uint64_t> size() const;
    /** Return advisory capabilities for reading, listing and creating children. */
    DocumentAccessHints accessHints() const;
    /** Return an absolute path usable by ordinary file APIs, if the provider exposes one. */
    std::optional<std::string> tryGetLocalPath() const;
    /** Also report path conversion errors. An unavailable path can be a successful query. */
    std::optional<std::string> tryGetLocalPath(FileDialogError& error) const;
    /** Return Android URI metadata for compatibility. Retain the handle to keep access. */
    std::string legacyAndroidUri() const;
private:
    friend struct dialog::Documents;
    std::shared_ptr<dialog::DocumentProvider> _provider;
};
/** Desktop save destination retaining the user's overwrite decision until a write is requested. */
class CC_DLL SaveTarget {
public:
    explicit operator bool() const { return bool(_target); }
    /** Return the selected local destination path when representable. */
    std::optional<std::string> tryGetLocalPath() const;
    /** Also report encoding or conversion errors for the selected path. */
    std::optional<std::string> tryGetLocalPath(FileDialogError& error) const;
private:
    friend struct dialog::Documents;
    DocumentHandle _target;
};
/** Cancellation handle for an accepted request. Dropping the handle leaves the request running. */
class CC_DLL DialogRequest {
public:
    explicit DialogRequest(uint64_t id = 0) : _id(id) {}
    /** Request cancellation on the engine thread. A native picker can remain visible until its backend dismisses it. */
    CancelResult cancel() const;
private:
    uint64_t _id;
};
/** Immediate submission outcome. An accepted request reports its terminal result through the callback. */
struct DialogSubmission {
    std::optional<DialogRequest> request;
    FileDialogError error;
};
/** Maximum bytes and elapsed seconds allowed for a document transfer. */
struct TransferLimits {
    uint64_t maxBytes = 512ull * 1024 * 1024;
    uint32_t timeoutSeconds = 300;
};
/** Transfer or listing outcome with resulting documents, a continuation token and any external write effect. */
struct DocumentResult {
    DialogStatus status = DialogStatus::Error;
    CancelReason cancelReason = CancelReason::None;
    FileDialogError error;
    std::vector<DocumentHandle> documents;
    std::string nextPage; ///< Empty at the end of a listing. The continuation belongs to this directory handle.
    ExternalEffect effect = ExternalEffect::None;
};
/** Engine-thread terminal callback for an accepted document operation. */
using DocumentCallback = std::function<void(DocumentResult)>;
/** I/O-worker reader. Borrow the stream only during this callback and return an error on failure. */
using DocumentReader = std::function<FileDialogError(io::Stream&)>;
/** Provider-aware file access and transfers for retained document or save handles. */
class CC_DLL DocumentAccess {
public:
    /** Create a local handle from an absolute UTF-8 path. Invalid paths yield an empty handle. */
    static DocumentHandle fromLocalPath(std::string absolutePath, DocumentKind kind = DocumentKind::File);
    /** Run the reader on the I/O worker while its grant is valid, then deliver completion on the engine thread. */
    static DialogSubmission withReadStream(DocumentHandle document, DocumentReader reader, DocumentCallback completion);
    /** Copy into a new file. An empty destination selects persistent app storage, otherwise supply an absolute filename. */
    static DialogSubmission importFile(DocumentHandle source, std::string destination, TransferLimits limits, DocumentCallback completion);
    /** List 1 to 1024 children. Start with an empty token and consume each continuation once with the same directory handle. */
    static DialogSubmission listChildren(DocumentHandle directory, std::string pageToken, uint32_t limit, DocumentCallback completion);
    /** Create a new child file in the granted directory and copy the source into it. */
    static DialogSubmission exportChild(DocumentHandle directory, std::string name, DocumentHandle source,
                                       TransferLimits limits, DocumentCallback completion);
    /** Write the source to the chosen save target using the overwrite decision captured by the picker. */
    static DialogSubmission writeTarget(SaveTarget target, DocumentHandle source, TransferLimits limits, DocumentCallback completion);
};
}
