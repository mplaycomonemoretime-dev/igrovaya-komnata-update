// Общая память между игрой и отдельным процессом камеры PS3 Eye.
#pragma once
#define PS3_MAGIC 0x31455350
#define PS3_W 640
#define PS3_H 480
enum { PS3_AUTO, PS3_EXPO, PS3_GAIN, PS3_BRIGHT, PS3_CONTR, PS3_HUE, PS3_SHARP, PS3_NCTL };
#pragma pack(push,4)
typedef struct {
  volatile int magic, state;          // state: 0 запускается, 1 идут кадры, <0 ошибка
  volatile int seq, idx, quit, fps10; // seq растёт с каждым кадром, idx — какой из 3 буферов готов
  volatile int sys;                   // код ошибки Windows
  volatile int ctl[16], ctlSeq;       // настройки камеры
  wchar_t path[400];                  // путь к устройству WinUSB
  int pad[16];
  unsigned char frame[3][PS3_W*PS3_H*4];
} Ps3Shm;
#pragma pack(pop)
