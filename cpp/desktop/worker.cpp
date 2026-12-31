// M1 control plane only. No capture libraries, database, or public endpoint.
#include <cstdio>
#include <cstring>
#include <windows.h>
int main() {
    if(GetFileType(GetStdHandle(STD_INPUT_HANDLE))!=FILE_TYPE_PIPE ||
       GetFileType(GetStdHandle(STD_OUTPUT_HANDLE))!=FILE_TYPE_PIPE) return 2;
    auto reply=[](const char* state){ std::puts(state); std::fflush(stdout); };
    reply("1 PAUSED");
    char line[48];
    while(std::fgets(line,sizeof(line),stdin)) {
        if(!std::strcmp(line,"1 TEST\n")) reply("1 TESTING");
        else if(!std::strcmp(line,"1 PAUSE\n")) reply("1 PAUSED");
        else if(!std::strcmp(line,"1 EXIT\n")) return 0;
        else return 3;
    }
    return 0;
}
