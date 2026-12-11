#define NOMINMAX
#include <windows.h>
#undef GetCurrentTime
#include "workshop_editor_controller.hpp"
#include "workshop_canvas_panel.hpp"
#include "workshop_image_catalog.hpp"
#include "workshop_save.hpp"
#include "../Preview/workshop_preview.hpp"
#include "../../../../src/workshop/editor/layout_items.hpp"
#include <algorithm>
#include <chrono>
#include <thread>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Microsoft.UI.Xaml.Controls.h>

using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;

namespace retro_canvas::windows::workshop {
EditorController::EditorController(Microsoft::UI::Dispatching::DispatcherQueue dispatcher,
                                   LocalizedText text,
                                   std::function<std::wstring(const std::exception &)> error,
                                   std::function<std::filesystem::path()> cli,
                                   std::function<std::optional<Game>()> currentGame,
                                   std::function<void()> redraw)
    : dispatcher_(std::move(dispatcher)), appText(std::move(text)), displayError(std::move(error)),
      cliPath_(std::move(cli)), currentGame_(std::move(currentGame)), redraw_(std::move(redraw)) {}

EditorController::~EditorController() {
    clearEditorPreview();
}

void EditorController::open(const Game &game, const std::filesystem::path &workspace) {
    EditorState state;
    state.context.workspace = workspace;
    state.context.layout = game.layout;
    state.context.profile = to_string(game.id);
    state.context.game_name = to_string(game.title);
    state.document = companion::workshop::editor::LayoutDocument::open(game.layout);
    state.draft.emplace(*state.document);
    state.saved_bytes = state.document->original_bytes();
    state.saved_draft = state.draft->serialize();
    clearEditorPreview();
    editor = std::move(state);
    refreshEditorImages(false);
    redraw_();
    startEditorPreview(game);
}

void EditorController::bindView(const EditorView &view) {
    editorPreview = view.preview;
    editorPreviewStatus = view.previewStatus;
    editorSelectionFrame = view.selection;
    editorSaveButton = view.save;
    editorSaveStatus = view.saveStatus;
    editorList = view.list;
    updateEditorSaveControls();
    if (editorPreviewSurface)
        showCanvasPreview(editorPreview, editorPreviewSurface);
    updateEditorSelection();
    updateEditorPreviewStatus();
}

bool EditorController::discardEditorDraft() {
    if (!editor || !editor->dirty)
        return true;
    if (MessageBoxW(GetActiveWindow(), appText("windows.workshop.discard_position_draft").c_str(),
                    appText("workshop.discard_title").c_str(),
                    MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES)
        return false;
    clearEditorPreview();
    editor.reset();
    return true;
}

void EditorController::clearEditorPreview() {
    ++editorPreviewGeneration;
    if (editorPreviewTimer) {
        editorPreviewTimer.Stop();
        editorPreviewTimer = nullptr;
    }
    editorPreview = nullptr;
    editorPreviewStatus = nullptr;
    editorSelectionFrame = nullptr;
    editorPreviewDocument = nullptr;
    editorSaveButton = nullptr;
    editorSaveStatus = nullptr;
    editorList = {};
    editorSaveMessage.clear();
    editorPreviewSurface = nullptr;
    editorPreviewLoadingSurface = nullptr;
    editorPreviewMessage.clear();
}

void EditorController::updateEditorSaveControls() {
    if (!editor)
        return;
    const auto &state = *editor;
    bool ready =
        state.dirty && state.previewed_revision && *state.previewed_revision == state.revision;
    if (editorSaveButton)
        editorSaveButton.IsEnabled(ready);
    if (editorSaveStatus) {
        editorSaveStatus.Text(editorSaveMessage);
        editorSaveStatus.Visibility(editorSaveStatus.Text().empty() ? Visibility::Collapsed
                                                                    : Visibility::Visible);
    }
}

void EditorController::updateEditorPreviewStatus() {
    if (!editorPreviewStatus)
        return;
    editorPreviewStatus.Text(editorPreviewMessage);
    editorPreviewStatus.Visibility(editorPreviewMessage.empty() ? Visibility::Collapsed
                                                                : Visibility::Visible);
}

void EditorController::saveEditorLayout() {
    using namespace retro_canvas::windows::workshop;
    if (!editor)
        return;
    auto &state = *editor;
    if (!state.dirty || !state.draft || !state.previewed_revision ||
        *state.previewed_revision != state.revision)
        return;
    try {
        auto data = state.draft->serialize();
        const auto result = saveLayout(state.context.layout, state.saved_bytes, data);
        if (result.status == SaveStatus::saved) {
            state.saved_bytes = data;
            state.saved_draft = data;
            state.dirty = false;
            editorSaveMessage.clear();
        } else if (result.status == SaveStatus::changed)
            editorSaveMessage = appText("workshop.changed_on_disk");
        else {
            std::wstring error;
            try {
                error = std::wstring(to_hstring(result.error).c_str());
            } catch (...) {
                error = L"Windows error";
            }
            editorSaveMessage =
                formatLocalized(appText("workshop.save_failed"), {{L"error", error}});
        }
    } catch (const std::exception &error) {
        editorSaveMessage =
            formatLocalized(appText("workshop.save_failed"), {{L"error", displayError(error)}});
    }
    updateEditorSaveControls();
}

void EditorController::updateEditorSelection() {
    if (!editorSelectionFrame)
        return;
    editorSelectionFrame.Visibility(Visibility::Collapsed);
    if (!editor || !editorPreviewSurface || editorPreviewDocument.is_null())
        return;
    const auto &state = *editor;
    const auto &selected = state.selections[static_cast<size_t>(state.tab)];
    if (!selected)
        return;
    try {
        auto frame =
            retro_canvas::windows::workshop::selectionFrame(editorPreviewDocument, *selected);
        if (!frame)
            return;
        Canvas::SetLeft(editorSelectionFrame, frame->x - 2.0);
        Canvas::SetTop(editorSelectionFrame, frame->y - 2.0);
        editorSelectionFrame.Width(frame->width + 4.0);
        editorSelectionFrame.Height(frame->height + 4.0);
        editorSelectionFrame.Visibility(Visibility::Visible);
    } catch (const std::exception &e) {
        OutputDebugStringA(e.what());
    }
}

fire_and_forget EditorController::acceptEditorPreview(uint64_t generation,
                                                      std::vector<uint8_t> bytes,
                                                      nlohmann::json document) {
    auto weak = weak_from_this();
    try {
        Windows::Storage::Streams::InMemoryRandomAccessStream stream;
        Windows::Storage::Streams::DataWriter writer(stream);
        writer.WriteBytes(bytes);
        co_await writer.StoreAsync();
        writer.DetachStream();
        stream.Seek(0);
        auto surface = Microsoft::UI::Xaml::Media::LoadedImageSurface::StartLoadFromStream(stream);
        if (auto self = weak.lock();
            self && self->editorPreviewGeneration == generation && self->editor) {
            self->editorPreviewLoadingSurface = surface;
            surface.LoadCompleted([weak, generation, stream, document = std::move(document)](
                                      auto const &loaded, auto const &args) mutable {
                if (auto self = weak.lock();
                    self && self->editorPreviewGeneration == generation && self->editor) {
                    self->editorPreviewLoadingSurface = nullptr;
                    try {
                        if (args.Status() !=
                            Microsoft::UI::Xaml::Media::LoadedImageSourceLoadStatus::Success)
                            throw std::runtime_error("Preview image could not be decoded");
                        if (self->editorPreview)
                            retro_canvas::windows::workshop::showCanvasPreview(self->editorPreview,
                                                                               loaded);
                        self->editorPreviewSurface = loaded;
                        self->editorPreviewDocument = std::move(document);
                        std::vector<std::string> componentCatalog;
                        const auto &catalog =
                            self->editorPreviewDocument.value("catalog", nlohmann::json::array());
                        if (catalog.is_array())
                            for (const auto &item : catalog)
                                if (item.is_object() && item.contains("name") &&
                                    item["name"].is_string())
                                    componentCatalog.push_back(item["name"].get<std::string>());
                        std::sort(componentCatalog.begin(), componentCatalog.end());
                        if (componentCatalog != self->editor->component_catalog) {
                            self->editor->component_catalog = std::move(componentCatalog);
                            retro_canvas::windows::workshop::updateComponentPicker(self->editorList,
                                                                                   *self->editor);
                        }
                        self->editor->previewed_revision = self->editor->revision;
                        self->editorPreviewMessage.clear();
                        self->updateEditorSelection();
                    } catch (...) {
                        self->editorPreviewMessage =
                            self->appText("windows.workshop.preview_failed");
                    }
                    self->updateEditorPreviewStatus();
                    self->updateEditorSaveControls();
                }
            });
        }
    } catch (...) {
        if (auto self = weak.lock();
            self && self->editorPreviewGeneration == generation && self->editor) {
            self->editorPreviewMessage = self->appText("windows.workshop.preview_failed");
            self->updateEditorPreviewStatus();
            self->updateEditorSaveControls();
        }
    }
}

void EditorController::startEditorPreview(const Game &game) {
    if (!editor)
        return;
    const auto generation = ++editorPreviewGeneration;
    auto weak = weak_from_this();
    auto dispatcher = dispatcher_;
    auto cli = cliPath_();
    auto workspace = editor->context.workspace;
    const auto draft =
        editor && editor->dirty && editor->draft ? editor->draft->serialize() : std::string{};
    std::thread([weak, dispatcher, generation, cli, workspace, game, draft] {
        auto result = retro_canvas::windows::workshop::loadWorkshopPreview(
            cli, workspace, game.layout, game.id, draft);
        dispatcher.TryEnqueue([weak, generation, result = std::move(result)]() mutable {
            if (auto self = weak.lock();
                self && self->editorPreviewGeneration == generation && self->editor) {
                if (result.bitmap.empty()) {
                    self->editorPreviewMessage = self->appText("windows.workshop.preview_failed");
                    if (!result.error.empty()) {
                        try {
                            self->editorPreviewMessage +=
                                L"\n" + std::wstring(to_hstring(result.error).c_str());
                        } catch (...) {
                        }
                    }
                    self->updateEditorPreviewStatus();
                    self->updateEditorSaveControls();
                } else
                    self->acceptEditorPreview(generation, std::move(result.bitmap),
                                              std::move(result.document));
            }
        });
    }).detach();
}

std::optional<std::string> EditorController::changeEditorDraft(
    const std::function<bool(companion::workshop::editor::LayoutDraft &)> &change) {
    try {
        if (!editor || !editor->draft)
            return {};
        auto &state = *editor;
        auto before = state.draft->serialize();
        auto candidate = *state.draft;
        if (!change(candidate))
            return {};
        auto after = candidate.serialize();
        if (after == before)
            return {};
        auto document = companion::workshop::editor::LayoutDocument::parse(after);
        state.draft = std::move(candidate);
        state.document = std::move(document);
        state.dirty = after != state.saved_draft;
        ++state.revision;
        ++editorPreviewGeneration;
        state.previewed_revision.reset();
        editorSaveMessage.clear();
        updateEditorSaveControls();
        if (!editorPreviewTimer) {
            editorPreviewTimer = dispatcher_.CreateTimer();
            editorPreviewTimer.IsRepeating(false);
            editorPreviewTimer.Interval(std::chrono::milliseconds(150));
            auto weak = weak_from_this();
            editorPreviewTimer.Tick([weak](auto &&, auto &&) {
                if (auto self = weak.lock(); self && self->editor)
                    if (auto game = self->currentGame_())
                        self->startEditorPreview(*game);
            });
        }
        editorPreviewTimer.Stop();
        editorPreviewTimer.Start();
        return after;
    } catch (const std::exception &error) {
        editorPreviewMessage = displayError(error);
        updateEditorPreviewStatus();
        return {};
    }
}

std::optional<std::string>
EditorController::changeEditorPosition(companion::workshop::editor::ItemSource source, int x,
                                       int y) {
    return changeEditorDraft(
        [source, x, y](auto &draft) { return draft.set_position(source, x, y); });
}

std::optional<std::string>
EditorController::changeEditorText(companion::workshop::editor::ItemSource source,
                                   const std::string &value) {
    return changeEditorDraft(
        [source, &value](auto &draft) { return draft.set_text(source, value); });
}

void EditorController::refreshEditorAfterListChange() {
    auto weak = weak_from_this();
    dispatcher_.TryEnqueue([weak] {
        if (auto self = weak.lock(); self && self->editor)
            self->redraw_();
    });
}

void EditorController::refreshEditorImages(bool rebuild) {
    if (!editor)
        return;
    auto &state = *editor;
    try {
        state.image_catalog = retro_canvas::windows::workshop::loadImageCatalog(
            state.context.workspace, state.context.profile, state.context.layout);
        state.image_catalog_error.clear();
    } catch (const std::exception &error) {
        state.image_catalog.clear();
        state.image_catalog_error = formatLocalized(appText("workshop.images_load_failed"),
                                                    {{L"error", displayError(error)}});
    }
    if (rebuild)
        refreshEditorAfterListChange();
}

void EditorController::addEditorEntry(companion::workshop::editor::ItemList list,
                                      const std::string &value) {
    if (!editor || value.empty())
        return;
    if (list == companion::workshop::editor::ItemList::images &&
        std::find(editor->image_catalog.begin(), editor->image_catalog.end(), value) ==
            editor->image_catalog.end())
        return;
    std::optional<companion::workshop::editor::ItemSource> added;
    if (changeEditorDraft([&](auto &draft) {
            added = draft.append(list, value);
            return added.has_value();
        })) {
        editor->selections[static_cast<size_t>(list)] = added;
        if (list == companion::workshop::editor::ItemList::texts)
            editor->new_text->clear();
        refreshEditorAfterListChange();
    }
}

std::optional<std::string>
EditorController::changeEditorImage(companion::workshop::editor::ItemSource source,
                                    const std::string &value) {
    if (!editor || std::find(editor->image_catalog.begin(), editor->image_catalog.end(), value) ==
                       editor->image_catalog.end())
        return {};
    return changeEditorDraft(
        [source, &value](auto &draft) { return draft.set_image(source, value); });
}

void EditorController::addEditorComponent(const std::string &name) {
    if (!editor || std::find(editor->component_catalog.begin(), editor->component_catalog.end(),
                             name) == editor->component_catalog.end())
        return;
    std::optional<companion::workshop::editor::ItemSource> added;
    if (changeEditorDraft([&](auto &draft) {
            added = draft.append(companion::workshop::editor::ItemList::components, name);
            return added.has_value();
        })) {
        editor->selections[static_cast<size_t>(companion::workshop::editor::ItemList::components)] =
            added;
        refreshEditorAfterListChange();
    }
}

void EditorController::removeEditorItem(companion::workshop::editor::ItemSource source) {
    if (changeEditorDraft([source](auto &draft) { return draft.remove(source); })) {
        editor->selections[static_cast<size_t>(source.list)].reset();
        refreshEditorAfterListChange();
    }
}

void EditorController::moveEditorItem(companion::workshop::editor::ItemSource source,
                                      std::size_t visualIndex) {
    using namespace companion::workshop::editor;
    if (!editor || !editor->document)
        return;
    auto &state = *editor;
    const auto entries = layout_items(*state.document, source.list);
    if (visualIndex >= entries.size() ||
        entries[visualIndex].source.container != source.container) {
        refreshEditorAfterListChange();
        return;
    }
    const auto target = entries[visualIndex].source.index;
    if (source.index == target) {
        refreshEditorAfterListChange();
        return;
    }
    if (changeEditorDraft([source, target](auto &draft) { return draft.move(source, target); })) {
        auto &selected = state.selections[static_cast<size_t>(source.list)];
        if (selected && selected->container == source.container) {
            auto &index = selected->index;
            if (index == source.index)
                index = target;
            else if (source.index < target && index > source.index && index <= target)
                --index;
            else if (source.index > target && index >= target && index < source.index)
                ++index;
        }
    }
    refreshEditorAfterListChange();
}
} // namespace retro_canvas::windows::workshop
