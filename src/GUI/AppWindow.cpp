#include "src/GUI/AppWindow.h"

#include "src/GUI/components/BeatmapInfo/BeatmapInfo.h"
#include "src/GUI/components/DragAndDrop/DragAndDrop.h"
#include "src/GUI/components/ReplayInfo/ReplayInfo.h"
#include "src/GUI/components/SettingsSummary/SettingsSummary.h"
#include "src/GUI/components/SettingsWindow/SettingsWindow.h"

#include "src/GUI/Theme/Theme.h"

#include "src/core/Beatmap/OsuFolder.h"
#include "src/core/FileUtils/osrLoader.h"

#include "src/core/BinaryReader.h"
#include "src/core/ReplayParser.h"
#include "src/core/RenderSettings/RenderSettingsStore.h"

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <GLFW/glfw3.h>
#include <iostream>
#include <stdexcept>


AppWindow::AppWindow(int width, int height, const char* title)
{
	if (!glfwInit()) {
		throw std::runtime_error("Failed to initialize GLFW");
	}

	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
	glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

	window_ = glfwCreateWindow(width, height, title, nullptr, nullptr);
	if (!window_) {
		glfwTerminate();
		throw std::runtime_error("Failed to create GLFW window");
	}

	//drag and drop
	glfwSetWindowUserPointer(window_, this);
	glfwSetDropCallback(window_, dropCallback);

	// glfwSetWindowSizeLimits(window_, 520, 360, GLFW_DONT_CARE, GLFW_DONT_CARE);

	glfwMakeContextCurrent(window_);
	glfwSwapInterval(1);

	// ImGui inicalization
	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	gui::applyTheme();

	ImGui_ImplGlfw_InitForOpenGL(window_, true);
	ImGui_ImplOpenGL3_Init("#version 330");

	SettingsLoadResult loaded = SettingsStorage::load(SettingsStorage::default_path());
	settings_ = loaded.settings;
	if (!loaded.error_message.empty()) {
		std::cerr << "Settings: " << loaded.error_message << "\n";
	}

	// first run: try to find the osu! folder on our own
	if (settings_.osu_folder.empty()) {
		settings_.osu_folder = detectOsuFolder();
		settingsDirty_ = !settings_.osu_folder.empty();
	}
}

AppWindow::~AppWindow()
{
	ImGui_ImplOpenGL3_Shutdown();
	ImGui_ImplGlfw_Shutdown();
	ImGui::DestroyContext();

	if (window_ != nullptr) {
		glfwDestroyWindow(window_);
		window_ = nullptr;
	}
	glfwTerminate();
}

void AppWindow::dropCallback(GLFWwindow* window, int count, const char** paths)
{
	if (count <= 0 || paths == nullptr) return;

	auto* app = static_cast<AppWindow*>(glfwGetWindowUserPointer(window));
	if (app) {
		std::filesystem::path droppedPath(reinterpret_cast<const char8_t*>(paths[0]));
		app->handleUploadedFile(droppedPath);
	}
}

void AppWindow::handleUploadedFile(const std::filesystem::path& path)
{
	std::string ext = path.extension().string();
	for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

	if (ext != ".osr") {
		selectedReplayPath_.reset();
		header_.reset();
		mapLookup_.reset();
		statusMessage_ = "Bad format (" + ext + "). Choose .osr.";
		return;
	}

	try {
		BinaryReader reader(loadFile(path));
		header_ = readReplayHeader(reader);

		selectedReplayPath_ = path;
		statusMessage_.clear();
		startMapLookup();
	}
	catch (const std::exception& e) {
		header_.reset();
		selectedReplayPath_.reset();
		mapLookup_.reset();
		statusMessage_ = e.what();
	}
}

std::filesystem::path AppWindow::lookupCacheFile() const
{
	return SettingsStorage::default_path().parent_path() / "beatmap_index.tsv";
}

void AppWindow::startMapLookup()
{
	if (!header_.has_value()) {
		mapLookup_.reset();
		return;
	}
	mapLookup_.start(header_->beatmapHash, settings_.osu_folder, lookupCacheFile());
}

void AppWindow::saveSettingsNow()
{
	std::string error;
	if (!SettingsStorage::save(SettingsStorage::default_path(), settings_, &error)) {
		std::cerr << "Settings save failed: " << error << "\n";
	}
	settingsDirty_ = false;
}

void AppWindow::run()
{
	while (!glfwWindowShouldClose(window_)) {
		glfwPollEvents();

		// start new frame
		ImGui_ImplOpenGL3_NewFrame();
		ImGui_ImplGlfw_NewFrame();
		ImGui::NewFrame();

		mapLookup_.poll();

		// the osu! folder was changed in settings -> look for the map again
		if (!showSettings_ && header_.has_value() &&
			mapLookup_.state() != MapState::Searching &&
			mapLookup_.lookedInFolder() != settings_.osu_folder) {
			startMapLookup();
		}

		ImGuiViewport* viewport = ImGui::GetMainViewport();
		ImGui::SetNextWindowPos(viewport->WorkPos);
		ImGui::SetNextWindowSize(viewport->WorkSize);

		ImGuiWindowFlags windowFlags =
			ImGuiWindowFlags_NoTitleBar |
			ImGuiWindowFlags_NoResize |
			ImGuiWindowFlags_NoMove |
			ImGuiWindowFlags_NoCollapse;

		ImGui::Begin("ROsu Main", nullptr, windowFlags);

		if (showSettings_) {
			// SETTINGS PAGE (whole window)
			const bool changed = gui::renderSettingsPage(settings_, showSettings_);
			settingsDirty_ |= changed;
			if (!showSettings_ && settingsDirty_) {
				saveSettingsNow();
			}
		}
		else {
			// LEFT COLUMN
			ImGui::BeginChild("LeftSidebar", ImVec2(390.0f, -1.0f));

			if (auto chosenPath = gui::renderDropZone(selectedReplayPath_, statusMessage_); chosenPath.has_value()) {
				handleUploadedFile(*chosenPath);
			}

			ImGui::Spacing();
			gui::renderReplayInfo(header_);

			ImGui::Spacing();
			gui::renderBeatmapInfo(mapLookup_);

			ImGui::Spacing();
			if (gui::renderSettingsSummary(settings_)) {
				showSettings_ = true;
			}

			ImGui::EndChild();

			ImGui::SameLine();

			// RIGHT COLUMN
			ImGui::BeginChild("PreviewArea", ImVec2(-1.0f, -1.0f), ImGuiChildFlags_Borders);
			ImGui::TextDisabled("Preview (16:9)");
			ImGui::EndChild();
		}

		ImGui::End();

		// clear and draw
		glClearColor(0.08f, 0.08f, 0.10f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT);

		ImGui::Render();
		ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

		// draw new frame
		glfwSwapBuffers(window_);
	}

	if (settingsDirty_) {
		saveSettingsNow();
	}
}