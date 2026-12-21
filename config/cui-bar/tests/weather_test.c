#define main bar_main
#include "../bar.c"
#undef main
#include <assert.h>
static const char valid[] = "{\"latitude\":52.5,\"current_units\":{\"temperature_2m\":\"°C\"},\"current\":{\"time\":\"2026-11-09T12:00\",\"interval\":900,\"temperature_2m\":12.3,\"weather_code\":3,\"is_day\":1}}";
static void fake_worker(const char *script, int should_work) {
    char dir[] = "/tmp/cui-weather-test-XXXXXX", path[256]; int fd[2], status; pid_t pid; Weather w; struct pollfd p;
    assert(mkdtemp(dir)); snprintf(path,sizeof path,"%s/curl",dir);
    { FILE *f=fopen(path,"w"); assert(f); fputs(script,f); fclose(f); assert(!chmod(path,0700)); }
    assert(!setenv("PATH",dir,1)); assert(!socketpair(AF_UNIX,SOCK_SEQPACKET,0,fd));
    pid=fork(); assert(pid>=0);
    if (!pid) { close(fd[0]); weather_worker(fd[1],52.5,4.9); }
    close(fd[1]); p=(struct pollfd){.fd=fd[0],.events=POLLIN}; assert(poll(&p,1,9000)==1);
    assert(recv(fd[0],&w,sizeof w,0)==sizeof w && w.configured);
    if (should_work) assert(w.available && !w.stale && w.temperature==12.3 && w.code==3 && w.updated>0);
    else assert(!w.available);
    close(fd[0]); assert(waitpid(pid,&status,0)==pid && WIFEXITED(status)); unlink(path); rmdir(dir);
}
int main(void) {
    double lat,lon; Weather w={0}; Bar b={0};
    assert(weather_location(NULL,NULL,&lat,&lon)==0);
    assert(weather_location("52.5","4.9",&lat,&lon)==1 && lat==52.5 && lon==4.9);
    assert(weather_location("91","0",&lat,&lon)<0 && weather_location("0","-181",&lat,&lon)<0);
    assert(weather_location("nan","0",&lat,&lon)<0 && weather_location("0;echo","0",&lat,&lon)<0);
    assert(weather_parse(valid,&w) && w.temperature==12.3 && w.code==3 && w.is_day==1);
    assert(!weather_parse("{\"current\":{\"temperature_2m\":5,\"weather_code\":3}}",&w));
    assert(!weather_parse("{\"current\":{\"temperature_2m\":5,\"temperature_2m\":6,\"weather_code\":3,\"is_day\":1}}",&w));
    assert(!weather_parse("{\"current\":{\"temperature_2m\":nan,\"weather_code\":3,\"is_day\":1}}",&w));
    assert(!weather_parse("{\"current\":{\"temperature_2m\":5,\"weather_code\":3.5,\"is_day\":1}}",&w));
    assert(!strcmp(weather_description(95),"Thunderstorm") && !strcmp(weather_description(73),"Snow"));
    b.width=1920; b.tag_count=9; b.weather.configured=1;
    { Layout l=layout(&b); int sx=l.tags+b.tag_count*28+22;
      assert(l.weather && hover_kind(&b,sx+320)==TIP_WEATHER && l.island >= sx+371); }
    b.width=800; assert(!layout(&b).weather);
    fake_worker("#!/bin/sh\nprintf '%s' '{\"current\":{\"temperature_2m\":12.3,\"weather_code\":3,\"is_day\":1}}'\n",1);
    fake_worker("#!/bin/sh\nexit 1\n",0);
    puts("opt-in weather configuration, parsing, layout and worker failures passed"); return 0;
}
