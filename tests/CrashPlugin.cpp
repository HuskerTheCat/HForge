// A fake plugin that crashes as soon as the host asks it for its factory, to prove a bad plugin can't take HForge down.
// (A crash in DllMain isn't enough: Windows turns that into a plain "couldn't load".)
extern "C" __declspec (dllexport) void* GetPluginFactory()
{
    *(volatile int*) nullptr = 1;
    return nullptr;
}
