#pragma once

#include "io/core/Document.h"

namespace cc {
class RenderView;
/** Generation token identifying a native window that can own a picker. */
class CC_DLL DialogParent {
public:
    /** Resolve the current Director view as the picker parent. */
    static DialogParent current();
    /** Register a host-owned view on the engine thread. Invalidate its token before closing the window. */
    static DialogParent registerView(RenderView* view);
    /** Retire this parent token and notify pending requests that the window closed. */
    void invalidate() const;
    /** Test whether the token carries a window generation. */
    explicit operator bool() const { return _generation != 0; }
    /** Return the generation used to distinguish successive window lifetimes. */
    uint64_t generation() const { return _generation; }
private:
    uint64_t _generation = 0;
};
/** Display label and matching filename extensions, MIME types and Apple type identifiers. */
struct FileDialogFilter {
    std::string label;
    std::vector<std::string> extensions, mimeTypes, appleTypeIdentifiers;
};
/** Parent, optional initial directory hint, filtering and selection limits for opening files. */
struct OpenFileOptions {
    DialogParent parent;
    std::string title;
    std::vector<FileDialogFilter> filters;
    std::optional<DocumentHandle> initialDirectory;
    bool allowMultiple = false; ///< Permit several documents in a single selection.
    bool allowAllFiles = true; ///< Offer an unrestricted choice alongside the supplied filters.
    uint32_t maxSelectionCount = 256;
};
/** Parent and optional title and initial directory hint for a folder picker. */
struct FolderOptions {
    DialogParent parent;
    std::string title;
    std::optional<DocumentHandle> initialDirectory;
};
/** Suggested filename, content filter and transfer limits for exporting a source document. */
struct ExportFileOptions : FolderOptions {
    std::string suggestedName;
    FileDialogFilter contentType;
    TransferLimits limits;
};
/** Desktop save picker options with a suggested filename. */
struct SaveTargetOptions : OpenFileOptions {
    std::string suggestedName;
};
/** Terminal picker outcome with selected handles and an optional zero-based filter index. */
struct SelectionResult {
    DialogStatus status = DialogStatus::Error;
    CancelReason cancelReason = CancelReason::None;
    std::vector<DocumentHandle> documents;
    std::optional<uint32_t> selectedFilter;
    FileDialogError error;
};
/** Export outcome, possible external write effect and destination information when available. */
struct ExportResult {
    DialogStatus status = DialogStatus::Error;
    CancelReason cancelReason = CancelReason::None;
    ExternalEffect effect = ExternalEffect::None;
    std::optional<DocumentHandle> destination;
    std::string displayName;
    FileDialogError error;
};
/** Save selection with the captured target and optional zero-based filter index. */
struct SaveTargetResult {
    DialogStatus status = DialogStatus::Error;
    CancelReason cancelReason = CancelReason::None;
    SaveTarget target;
    std::optional<uint32_t> selectedFilter;
    FileDialogError error;
};
/** Runtime picker support on the current backend. Inspect the flag for the intended operation. */
struct DialogCapabilities {
    std::string backend, unavailableReason;
    bool available = false, openFiles = false, multipleFiles = false, pickFolder = false,
         exportFile = false, chooseSaveTarget = false, initialDirectoryHint = false,
         selectedFilter = false, physicalDismiss = false;
};
/** Submit native pickers on the engine thread. An accepted request completes on a later frame while its session remains alive. */
class CC_DLL FileDialog {
public:
    /** Inspect the active backend and supported picker features. */
    static DialogCapabilities capabilities();
    /** Ask the user to select one or more files. The callback receives provider-backed handles. */
    static DialogSubmission openFiles(OpenFileOptions options, std::function<void(SelectionResult)> completion);
    /** Ask the user to select a directory. Keep its handle for listing children and creating exports. */
    static DialogSubmission pickFolder(FolderOptions options, std::function<void(SelectionResult)> completion);
    /** Capture a desktop save destination and overwrite decision. Use DocumentAccess::writeTarget to write later. */
    static DialogSubmission chooseSaveTarget(SaveTargetOptions options, std::function<void(SaveTargetResult)> completion);
    /** Export the source through the system picker. Inspect both status and external effect before retrying. */
    static DialogSubmission exportFile(ExportFileOptions options, DocumentHandle source, std::function<void(ExportResult)> completion);
};
}
