#include <ct/platform/sdl_lifecycle.hpp>

#include <iostream>
#include <string_view>

namespace
{

void print_usage(std::ostream& out)
{
  out << "Usage: gorgon-ritcher [--headless] [--help]\n";
}

}  // namespace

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
      print_usage(std::cout);
      return 0;
    }
    else
    {
      std::cerr << "gorgon-ritcher: unknown option: " << argument << '\n';
      print_usage(std::cerr);
      return 2;
    }
  }

  ct::platform::SdlLifecycle lifecycle;
  ct::core::Status status = lifecycle.initialize();
  if (!status)
  {
    const ct::core::Diagnostic& diagnostic = status.diagnostics().front();
    std::cerr << "gorgon-ritcher: " << diagnostic.code << ": " << diagnostic.message << '\n';
    return 1;
  }

  std::cout << "gorgon-ritcher: foundation ready" << (headless ? " (headless)" : " (headless default)") << '\n';

  lifecycle.shutdown();
  return 0;
}
