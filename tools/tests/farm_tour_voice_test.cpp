#include "farm/system/FarmTourVoice.h"
#include "farm/system/FarmFieldAudioSystem.h"
#include <cassert>
#include <chrono>
#include <thread>
#include <iostream>

int main() {
    assert(SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)));
    {
        Audio audio;
        assert(audio.Initialize());
        farm::tour::RoadVoice voice;
        voice.Initialize(&audio);
        assert(audio.GetStatistics().loadedClipCount==12);
        for(unsigned i=0;i<12;++i) {
            farm::tour::RoadTalk::Bubble bubble{i,{},1.f};
            voice.Update(bubble,25);
            assert(audio.GetStatistics().activeVoiceCount==1);
            bubble.gain=.1f; voice.Update(bubble,25);
            assert(audio.GetStatistics().activeVoiceCount==1);
            voice.Update({},25);
            assert(audio.GetStatistics().activeVoiceCount==0);
        }
        farm::tour::RoadTalk::Bubble bubble{4,{},.1f};
        const auto until=std::chrono::steady_clock::now()+std::chrono::milliseconds(1900);
        do {
            voice.Update(bubble,15);
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            audio.Update(.01f);
        } while(std::chrono::steady_clock::now()<until);
        assert(audio.GetStatistics().activeVoiceCount==0);
        voice.Stop(); voice.Update(bubble,0);
        assert(audio.GetStatistics().activeVoiceCount==0);
        voice.Finalize();
        assert(audio.GetStatistics().loadedClipCount==0);
        farm::FarmFieldAudioSystem field;
        assert(field.Initialize(&audio));
        for(auto step:{farm::FieldCue::StepEarth,farm::FieldCue::StepTimber}) {
            farm::FieldCues cues;
            farm::Mark(cues,step);
            assert(field.Update(cues,true,.02f,50,0,FarmTool::Hoe,0)==cues);
            assert(audio.GetStatistics().activeVoiceCount>0);
            assert(field.Update(cues,true,.02f,0,100,FarmTool::Hoe,0).none());
            assert(field.Update(cues,false,.02f,50,0,FarmTool::Hoe,0).none());
        }
        farm::FieldCues splash;
        farm::Mark(splash,farm::FieldCue::StepWater);
        assert(field.Update(splash,true,.02f,50,0,FarmTool::Hoe,0).none());
        assert(field.Update(splash,true,.02f,0,35,FarmTool::Hoe,0)==splash);
        assert(audio.GetStatistics().activeVoiceCount>0);
        field.Stop();
        assert(audio.GetStatistics().activeVoiceCount==0);
        field.Finalize();
        assert(audio.GetStatistics().loadedClipCount==0);
    }
    CoUninitialize();
    std::cout<<"PASS: XAudio2 loaded 12 road clips, single voice, range exit, no retrigger, mute, cleanup\n";
}
