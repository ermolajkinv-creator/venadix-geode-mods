#pragma once
#include "take.hpp"
#include <Geode/Geode.hpp>
#include <memory>

// This voice is independent of GD's editor playback. Its playhead is also the tap clock.
namespace winterbeat {
using namespace geode::prelude;
class Song {
    FMOD::Sound* sound = nullptr;
    FMOD::Channel* voice = nullptr;
    std::unique_ptr<unsigned char[]> asset;
    std::vector<FMOD::Channel*> paused;
    unsigned duration = 0;

public:
    ~Song() {
        stop();
        if (sound)
            sound->release();
    }
    std::string load(GJGameLevel* level) {
        if (sound)
            return {};
        auto engine = FMODAudioEngine::sharedEngine();
        auto files = CCFileUtils::sharedFileUtils();
        if (!level || !engine || !engine->m_system)
            return "Audio is unavailable.";
        auto name = level->m_songID > 0 ? MusicDownloadManager::sharedState()->pathForSong(level->m_songID)
                                        : level->getAudioFileName();
        if (name.empty())
            return "Choose a song in the level settings.";
        auto path = files->fullPathForFilename(name.c_str(), false);
        auto mode = FMOD_CREATESTREAM | FMOD_LOOP_OFF | FMOD_ACCURATETIME;
        auto result = engine->m_system->createSound(path.c_str(), mode, nullptr, &sound);
        // Some Android installations keep the built-in songs inside the APK.
        if (result != FMOD_OK && files->isFileExist(name)) {
            unsigned long size = 0;
            asset.reset(files->getFileData(name.c_str(), "rb", &size));
            if (asset && size && size <= std::numeric_limits<unsigned>::max()) {
                FMOD_CREATESOUNDEXINFO info{};
                info.cbsize = sizeof(info);
                info.length = static_cast<unsigned>(size);
                result = engine->m_system->createSound(reinterpret_cast<char const*>(asset.get()),
                                                       mode | FMOD_OPENMEMORY, &info, &sound);
            }
        }
        if (result != FMOD_OK) {
            sound = nullptr;
            asset.reset();
            return "Download the level song, then try again.";
        }
        if (sound->getLength(&duration, FMOD_TIMEUNIT_MS) != FMOD_OK || !duration) {
            sound->release();
            sound = nullptr;
            asset.reset();
            return "Could not read the song duration.";
        }
        return {};
    }
    std::string play(Millis start) {
        stop();
        if (!sound || start >= duration)
            return "The starting point is past the end of the song.";
        auto engine = FMODAudioEngine::sharedEngine();
        if (engine->m_system->playSound(sound, engine->m_backgroundMusicChannel, true, &voice) != FMOD_OK ||
            voice->setPosition(start, FMOD_TIMEUNIT_MS) != FMOD_OK) {
            stop();
            return "Could not start the song here.";
        }
        for (auto const& [id, music] : engine->m_fmodMusic) {
            auto channel = engine->getActiveMusicChannel(id);
            bool active = false, wasPaused = true;
            if (channel && channel != voice && channel->isPlaying(&active) == FMOD_OK && active &&
                channel->getPaused(&wasPaused) == FMOD_OK && !wasPaused && channel->setPaused(true) == FMOD_OK)
                paused.push_back(channel);
        }
        if (voice->setPaused(false) != FMOD_OK) {
            stop();
            return "Could not unpause the song.";
        }
        return {};
    }
    std::optional<Millis> position() const {
        bool active = false;
        unsigned ms = 0;
        if (!voice || voice->isPlaying(&active) != FMOD_OK || !active ||
            voice->getPosition(&ms, FMOD_TIMEUNIT_MS) != FMOD_OK)
            return {};
        return ms;
    }
    void stop() {
        if (voice) {
            voice->stop();
            voice = nullptr;
        }
        for (auto channel : paused)
            channel->setPaused(false);
        paused.clear();
    }
};
} // namespace winterbeat
