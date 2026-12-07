#pragma once
#include "audio/Audio.h"
#include "farm/system/FarmTourTalk.h"

namespace farm::tour {
// One foreground speaker. Clip handles outlive the source voice, never the session Audio.
class RoadVoice final {
public:
    RoadVoice()=default;
    RoadVoice(const RoadVoice&)=delete;
    RoadVoice& operator=(const RoadVoice&)=delete;
    ~RoadVoice() { Finalize(); }
    void Initialize(Audio* audio) {
        Finalize();
        audio_=audio;
        if(audio_) for(size_t i=0;i<clips.size();++i)
            handles_[i]=audio_->LoadAudio(std::string("Resources/farm/farmer/voice/")+clips[i].file);
    }
    void Update(const std::optional<RoadTalk::Bubble>& bubble,int percent) {
        if(!audio_ || !bubble || bubble->line>=clips.size()) { Stop(); return; }
        const unsigned line=bubble->line;
        constexpr float conversationGain=.78f;
        const float gain=conversationGain*.01f*std::clamp(percent,0,100)*bubble->gain;
        if(line!=line_) {
            Stop(); line_=line;
            if(handles_[line] && gain>0) {
                Audio::PlaySettings settings;
                settings.volume=gain;
                voice_=audio_->Play(handles_[line],settings);
            }
        } else if(voice_) {
            (void)audio_->SetVoiceVolume(voice_,gain);
        }
    }
    void Stop() noexcept {
        if(audio_ && voice_) (void)audio_->StopVoice(voice_);
        voice_={}; line_=clips.size();
    }
    void Finalize() noexcept {
        Stop();
        if(audio_) for(auto clip:handles_) if(clip) (void)audio_->UnloadAudio(clip);
        handles_={}; audio_=nullptr;
    }
private:
    Audio* audio_{};
    std::array<AudioClipHandle,clips.size()> handles_{};
    AudioVoiceHandle voice_{};
    size_t line_=clips.size();
};
}
