#include <ct/platform/sdl_lifecycle.hpp>

#include <cstdio>
#include <print>
#include <string_view>

namespace
{

void PrintUsage(std::FILE* out)
{
  std::println(out, "Usage: gorgon-ritcher [--headless] [--help]");
}

} // namespace

int main(int argc, char** argv)
{
  bool headless = false;

  for (int index = 1; index < argc; ++index)
  {
    const std::string_view argument(argv[index]);
    if (argument == "--headless")
      headless = true;
    else if (argument == "--help" || argument == "-h")
    {
      PrintUsage(stdout);
      return 0;
    }
    else
    {
      std::println(stderr, "gorgon-ritcher: unknown option: {}", argument);
      PrintUsage(stderr);
      return 2;
    }
  }

  CT::Platform::SDLLifecycle lifecycle;
  CT::Core::Status status = lifecycle.Initialize();
  if (!status)
  {
    const CT::Core::Diagnostic& diagnostic = status.Diagnostics().front();
    std::println(stderr, "gorgon-ritcher: {}: {}", diagnostic.code, diagnostic.message);
    return 1;
  }

  std::println("gorgon-ritcher: foundation ready{}", headless ? " (headless)" : " (headless default)");

  lifecycle.Shutdown();
  return 0;
}
