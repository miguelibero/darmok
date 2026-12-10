#include <darmok/asset.hpp>
#include <darmok/asset_core.hpp>

using namespace darmok;

class CommandLineFileImporter final : public BaseCommandLineFileImporter
{
  protected:
    Task<expected<Paths, std::string>> getOutputPaths(std::stop_token stop, const Config& config) const noexcept override
    {
        DarmokAssetFileImporter importer{config};
        co_return co_await importer.getOutputPaths(stop);
    }

    Task<bool> import(std::stop_token stop, const Config& config, std::ostream& log) const noexcept override
    {
        DarmokAssetFileImporter importer{config};
        co_return co_await importer.run(stop, log);
    }
};

int main(int argc, const char* argv[])
{
    return CommandLineFileImporter().run(CmdArgs(argv, argc));
}