#include <ct/platform/sdl_lifecycle.hpp>

#include <iostream>
#include <string_view>

namespace
{

void PrintUsage(std::ostream& out)
{
  out << "Usage: gorgon-ritcher [--headless] [--help]\n";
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
      PrintUsage(std::cout);
      return 0;
    }
    else
    {
      std::cerr << "gorgon-ritcher: unknown option: " << argument << '\n';
      PrintUsage(std::cerr);
      return 2;
    }
  }

  CT::Platform::SDLLifecycle lifecycle;
  CT::Core::Status status = lifecycle.Initialize();
  if (!status)
  {
    const CT::Core::Diagnostic& diagnostic = status.Diagnostics().front();
    std::cerr << "gorgon-ritcher: " << diagnostic.code << ": " << diagnostic.message << '\n';
    return 1;
  }

  std::cout << "gorgon-ritcher: foundation ready" << (headless ? " (headless)" : " (headless default)") << '\n';

  lifecycle.Shutdown();
  return 0;
}
