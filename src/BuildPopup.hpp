#pragma once
#include "LevelBuilder.hpp"
#include <Geode/Geode.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/ui/Toggler.hpp>

namespace yfad {
    struct BuildOptions {
        int seconds = 60;
        std::array<bool, kModeCount> modes {true, true, true, true, true, true, true, true};
        bool speedChanges = true;
        bool decorate = true;
        bool music = true;
        int songID = 0;  // 0 = no song of your own
    };
    /// Kept while the game runs and saved with the mod.
    BuildOptions& buildOptions();

    /// One button for every difficulty. A click builds a level.
    class BuildPopup : public geode::Popup, public MusicDownloadDelegate {
    public:
        /// Called after a level was built; the song is empty when the music stayed the same.
        using Done = std::function<void(bool decorate, std::string const& song)>;
        static BuildPopup* open(LevelEditorLayer* layer, Done done);
        void build(Difficulty difficulty);

    protected:
        bool init(LevelEditorLayer* layer, Done done);
        void onClose(cocos2d::CCObject* sender) override;

    private:
        void onDifficulty(cocos2d::CCObject* sender);
        void onLength(cocos2d::CCObject* sender);
        void onRemove(cocos2d::CCObject* sender);
        void start(Difficulty difficulty);
        void run(float);
        void getSong(int id);
        void waitForSong(float);
        void songFailed(std::string const& why);
        void loadSongInfoFinished(SongInfoObject* object) override;
        void loadSongInfoFailed(int id, GJSongError error) override;
        void downloadSongFailed(int id, GJSongError error) override;
        void onExit() override;
        void setStatus(std::string const& text, cocos2d::ccColor3B color = {255, 255, 255});
        void updateLength();

        LevelEditorLayer* m_editor = nullptr;
        Done m_done;
        cocos2d::CCLabelBMFont* m_length = nullptr;
        cocos2d::CCLabelBMFont* m_status = nullptr;
        Difficulty m_difficulty = Difficulty::Easy;
        geode::TextInput* m_song = nullptr;
        int m_waiting = 0;        // id of the song that is being downloaded
        float m_waited = 0;
        bool m_asked = false;     // the download itself was started
        bool m_busy = false;
    };
}
