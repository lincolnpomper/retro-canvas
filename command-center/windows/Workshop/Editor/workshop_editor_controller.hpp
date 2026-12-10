#pragma once
#include "workshop_editor_host.hpp"
#include "workshop_editor_view.hpp"
#include "../../Catalog/game_catalog.hpp"
#include <functional>
#include <memory>
#include <nlohmann/json.hpp>
#include <winrt/Microsoft.UI.Dispatching.h>
#include <winrt/Microsoft.UI.Xaml.Media.h>

namespace retro_canvas::windows::workshop {

// Owns the editor session and its asynchronous preview; callbacks connect it
// to the surrounding game screen without giving it ownership of the app.
class EditorController : public EditorHost, public std::enable_shared_from_this<EditorController> {
  public:
    EditorController(winrt::Microsoft::UI::Dispatching::DispatcherQueue dispatcher,
                     LocalizedText text, std::function<std::wstring(const std::exception &)> error,
                     std::function<std::filesystem::path()> cli,
                     std::function<std::optional<Game>()> currentGame,
                     std::function<void()> redraw);
    ~EditorController();
    void open(const Game &game, const std::filesystem::path &workspace);
    void bindView(const EditorView &view);
    bool discardEditorDraft();
    void clearEditorPreview();
    void updateEditorSaveControls();
    void updateEditorPreviewStatus();
    void saveEditorLayout();
    void updateEditorSelection();
    void startEditorPreview(const Game &game);
    std::optional<std::string> changeEditorPosition(companion::workshop::editor::ItemSource source,
                                                    int x, int y);
    std::optional<std::string> changeEditorText(companion::workshop::editor::ItemSource source,
                                                const std::string &value);
    void refreshEditorImages(bool rebuild);
    void addEditorEntry(companion::workshop::editor::ItemList list, const std::string &value);
    std::optional<std::string> changeEditorImage(companion::workshop::editor::ItemSource source,
                                                 const std::string &value);
    void addEditorComponent(const std::string &name);
    void removeEditorItem(companion::workshop::editor::ItemSource source);
    void moveEditorItem(companion::workshop::editor::ItemSource source, std::size_t visualIndex);

  private:
    winrt::Microsoft::UI::Dispatching::DispatcherQueue dispatcher_;
    LocalizedText appText;
    std::function<std::wstring(const std::exception &)> displayError;
    std::function<std::filesystem::path()> cliPath_;
    std::function<std::optional<Game>()> currentGame_;
    std::function<void()> redraw_;
    std::uint64_t editorPreviewGeneration = 0;
    winrt::Microsoft::UI::Xaml::Controls::Grid editorPreview{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::TextBlock editorPreviewStatus{nullptr},
        editorSaveStatus{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::Button editorSaveButton{nullptr};
    LayoutListView editorList;
    winrt::Microsoft::UI::Xaml::Controls::Border editorSelectionFrame{nullptr};
    nlohmann::json editorPreviewDocument;
    winrt::Microsoft::UI::Xaml::Media::LoadedImageSurface editorPreviewSurface{nullptr},
        editorPreviewLoadingSurface{nullptr};
    winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer editorPreviewTimer{nullptr};
    std::wstring editorPreviewMessage, editorSaveMessage;
    winrt::fire_and_forget acceptEditorPreview(std::uint64_t generation,
                                               std::vector<std::uint8_t> bytes,
                                               nlohmann::json document);
    std::optional<std::string> changeEditorDraft(
        const std::function<bool(companion::workshop::editor::LayoutDraft &)> &change);
    void refreshEditorAfterListChange();
};
} // namespace retro_canvas::windows::workshop
