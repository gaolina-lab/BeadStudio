#include "dock.h"
#include <atomic>
#include <cmath>
#include <cstring>
#include <vector>
#include <numbers>
#ifdef Q_OS_WIN
#include <qt_windows.h>
#include <mmsystem.h>
#elif defined(Q_OS_MACOS)
#include <AudioToolbox/AudioToolbox.h>
#endif

namespace {
constexpr int rate=32000;
using Samples=std::vector<qint16>;

// Short near-field cues. All gain is applied to our own PCM, never the device.
Samples synth(Sound cue, float volume){
    struct Voice { double seconds,hz,decay,tone,noise; };
    constexpr Voice voices[] = {
        {.060,1470,80,.38,.14},  // load
        {.073,1030,73,.48,.17},  // place
        {.055,1720,86,.28,.11},  // pick / return
        {.178, 340,18,.04,.33},  // wax paper
        {.122, 230,16,.04,.24},  // iron
        {.171, 890,14,.06,.36},  // peel
        {.590, 736,26,.24,.17},  // lift, followed by a soft three-note chime
        {.310, 784,15,.27,.00}   // new tool
    };
    const auto voice=voices[int(cue)];
    Samples pcm(qRound(voice.seconds*rate));
    quint32 seed=0x53ace1;
    double noise=0;
    for(int i=0;i<int(pcm.size());++i){
        const double t=double(i)/rate;
        const double rise=std::min(1.,t/.0008);
        const double fade=std::min(1.,(voice.seconds-t)/.010);
        const double phase=2*std::numbers::pi*voice.hz*t;
        seed=seed*1664525u+1013904223u;
        const double random=(seed>>8)*(1./8388608.)-1.;
        noise+=.37*(random-noise);
        double value=std::exp(-t*voice.decay)*
            (voice.tone*(std::sin(phase)+.25*std::sin(2.36*phase))+voice.noise*noise);
        if(cue==Sound::Place&&t>.006){
            const double u=t-.006;
            value+=.17*std::sin(2*std::numbers::pi*618*u)*std::exp(-96*u);
        }
        if(cue==Sound::Lift){
            auto chime=[&](double start,double hz){
                double u=t-start;
                if(u<=0)return 0.;
                const auto a=2*std::numbers::pi*hz*u;
                return .19*std::min(1.,u/.005)*std::exp(-14*u)*(std::sin(a)+.14*std::sin(a*2.01));
            };
            value+=chime(.055,880)+chime(.137,1108.73)+chime(.211,1318.51);
        }
        if(cue==Sound::Unlock&&t>.075){
            const double u=t-.075;
            value+=.24*std::exp(-u*15)*std::sin(2*std::numbers::pi*1174.66*u);
        }
        pcm[i]=qint16(std::clamp(value*rise*fade,-1.,1.)*volume*21000);
    }
    return pcm;
}

class Sounds final : public QObject {
    QTimer idle;
#ifdef Q_OS_WIN
    HWAVEOUT device=nullptr;
    struct Channel { WAVEHDR head{}; Samples pcm; };
    std::array<Channel,4> channels;
    void playBuffer(Samples samples){
        if(!device){
            WAVEFORMATEX format{WAVE_FORMAT_PCM,1,rate,rate*2,2,16,0};
            if(waveOutOpen(&device,WAVE_MAPPER,&format,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR){
                device=nullptr;
                return;
            }
        }
        for(auto &ch:channels){
            auto &head=ch.head;
            if(head.dwFlags&WHDR_PREPARED){
                if(!(head.dwFlags&WHDR_DONE))continue;
                if(waveOutUnprepareHeader(device,&head,sizeof(head))!=MMSYSERR_NOERROR)continue;
            }
            ch.pcm=std::move(samples);
            head={};
            head.lpData=reinterpret_cast<LPSTR>(ch.pcm.data());
            head.dwBufferLength=DWORD(ch.pcm.size()*sizeof(qint16));
            if(waveOutPrepareHeader(device,&head,sizeof(head))==MMSYSERR_NOERROR)
                waveOutWrite(device,&head,sizeof(head));
            return;
        }
    }
    void closeDevice(){
        if(!device)return;
        waveOutReset(device);
        for(auto &ch:channels)if(ch.head.dwFlags&WHDR_PREPARED)
            waveOutUnprepareHeader(device,&ch.head,sizeof(ch.head));
        waveOutClose(device);
        device=nullptr;
    }
#elif defined(Q_OS_MACOS)
    AudioQueueRef queue=nullptr;
    std::atomic<int> pending{0};
    static void finished(void *user,AudioQueueRef audio,AudioQueueBufferRef buf){
        AudioQueueFreeBuffer(audio,buf);
        --static_cast<Sounds*>(user)->pending;
    }
    void playBuffer(const Samples &samples){
        if(pending.load()>=4)return;
        if(!queue){
            AudioStreamBasicDescription desc{};
            desc.mFormatID=kAudioFormatLinearPCM;
            desc.mFormatFlags=kLinearPCMFormatFlagIsSignedInteger|kLinearPCMFormatFlagIsPacked;
            desc.mSampleRate=rate;
            desc.mChannelsPerFrame=1;
            desc.mBytesPerPacket=desc.mBytesPerFrame=2;
            desc.mFramesPerPacket=1;
            desc.mBitsPerChannel=16;
            if(AudioQueueNewOutput(&desc,&finished,this,nullptr,nullptr,0,&queue)!=noErr){
                queue=nullptr;
                return;
            }
        }
        AudioQueueBufferRef buf=nullptr;
        UInt32 size=UInt32(samples.size()*sizeof(qint16));
        if(AudioQueueAllocateBuffer(queue,size,&buf)!=noErr)return;
        std::memcpy(buf->mAudioData,samples.data(),size);
        buf->mAudioDataByteSize=size;
        ++pending;
        if(AudioQueueEnqueueBuffer(queue,buf,0,nullptr)!=noErr){
            --pending;
            AudioQueueFreeBuffer(queue,buf);
            return;
        }
        AudioQueueStart(queue,nullptr);
    }
    void closeDevice(){
        if(!queue)return;
        AudioQueueDispose(queue,true);
        queue=nullptr;
        pending.store(0);
    }
#else
    void playBuffer(const Samples &){}
    void closeDevice(){}
#endif
public:
    Sounds():QObject(qApp){
        idle.setSingleShot(true);
        connect(&idle,&QTimer::timeout,this,&Sounds::closeDevice);
        connect(qApp,&QCoreApplication::aboutToQuit,this,&Sounds::closeDevice);
    }
    ~Sounds() override {closeDevice();}
    void mute(){idle.stop();closeDevice();}
    void play(Sound cue,float volume){
        playBuffer(synth(cue,volume));
        idle.start(700);
    }
};
}

void playSound(Sound sound,float volume){
    static QPointer<Sounds> sounds;
    if(!qApp||QCoreApplication::closingDown())return;
    if(!(volume>0)){if(sounds)sounds->mute();return;}
    if(!sounds)sounds=new Sounds;
    sounds->play(sound,std::min(volume,1.f));
}
