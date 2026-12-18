int InitLegacyConversionData(void);
struct Config *ReadAllConfigs(void);
void FreeAllConfigs(struct Config *cfg);
int ReReadConfigs(void);
#ifndef NIKOM_AMIGA
void FreeRetiredConfigs(void);
#endif
