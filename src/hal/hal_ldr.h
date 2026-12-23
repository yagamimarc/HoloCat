#pragma once
namespace ldr {
void begin();
void sample();
int raw();
float lux();
float eyeLux();
void report(char *buf,int size);
bool command(const char *cmd);
}
