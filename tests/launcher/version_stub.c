/* BT-136: a stand-in program for the launcher's update tests. --version: answers with the text of version-says.txt
   beside it, as a release's launcher answers with its own version (a file, not a variable: SDL starts a program with
   the environment it read at its start). --sleep N: runs N seconds, a program to be found running by its path. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(_WIN32)
#include <windows.h>
#else
#include <unistd.h>
#endif

int main(int argc, char** argv) {
  if (argc > 2 && strcmp(argv[1], "--sleep") == 0) {
#if defined(_WIN32)
    Sleep(1000u * (unsigned)atoi(argv[2]));
#else
    sleep((unsigned)atoi(argv[2]));
#endif
    return 0;
  }
  char path[4096 + 32], says[64] = "";
#if defined(_WIN32)
  DWORD n = GetModuleFileNameA(NULL, path, 4096);
#else
  size_t n = strlen(argv[0]) < 4096 ? strlen(argv[0]) : 0;
  memcpy(path, argv[0], n);
#endif
  while (n > 0 && path[n - 1] != '\\' && path[n - 1] != '/') --n;
  strcpy(path + n, "version-says.txt");
  FILE* f = fopen(path, "rb");
  if (f) {
    size_t got = fread(says, 1, sizeof says - 1, f);
    says[got] = 0;
    fclose(f);
  }
  if (argc > 1 && strcmp(argv[1], "--version") == 0) printf("MechWarrior 3 Rebuild %s\n", says);
  return 0;
}
