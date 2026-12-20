#pragma once
#include <SDL2/SDL.h>
#include <atomic>
#include <cmath>
#include <cstdint>
// Cockpit vibration and drive electronics. All synthesis state belongs to the audio thread.
class Audio{
 SDL_AudioDeviceID device=0;
 std::atomic<float> level{},charge{},warp{},event{};
 float engine=0,pitch=0,air=0,pulse=0,tone=0,hum=0,filtered=0;
 uint32_t noise=92834;
 static void callback(void* obj,Uint8* dst,int bytes){
  auto& a=*static_cast<Audio*>(obj);
  float level=a.level.load(),ramp=a.charge.load(),tunnel=a.warp.load();
  float transient=a.event.exchange(0);if(transient>0)a.pulse=transient;
  auto* out=reinterpret_cast<float*>(dst);
  for(int i=0;i<bytes/4;i++){
   a.engine+=(level-a.engine)*.0015f;
   a.pitch+=(ramp-a.pitch)*.001f;
   a.air+=(tunnel-a.air)*.0007f;
   a.noise=a.noise*1664525u+1013904223u;
   float n=float(a.noise>>8)/8388608-1;
   a.filtered+=(n-a.filtered)*.065f;
   a.tone+=.0001308997f*(65+280*a.pitch+65*a.air);
   a.hum+=.0001308997f*(36+14*a.engine);
   if(a.tone>6.283185f)a.tone-=6.283185f;
   if(a.hum>6.283185f)a.hum-=6.283185f;
   out[i]=a.engine*(.06f*sinf(a.hum)+.028f*sinf(3*a.hum)+.15f*a.filtered)
     +a.pitch*.04f*sinf(a.tone)+a.air*.24f*a.filtered
     +a.pulse*(.18f*sinf(a.hum)+.28f*a.filtered);
   a.pulse*=.99989f;
  }
 }
public:
 bool active=false;
 void toggle(){
  if(!device){
   if(SDL_InitSubSystem(SDL_INIT_AUDIO))return;
   SDL_AudioSpec spec{};spec.freq=48000;spec.channels=1;spec.format=AUDIO_F32SYS;
   spec.samples=512;spec.callback=callback;spec.userdata=this;
   device=SDL_OpenAudioDevice(nullptr,0,&spec,nullptr,0);
   if(!device)return;
  }
  active=!active;SDL_PauseAudioDevice(device,!active);
 }
 void update(float thrust,float ramp,float tunnel,float hit=0){
  level=thrust;charge=ramp;warp=tunnel;if(hit>0)event=hit;
 }
 ~Audio(){if(device)SDL_CloseAudioDevice(device);SDL_QuitSubSystem(SDL_INIT_AUDIO);}
};
