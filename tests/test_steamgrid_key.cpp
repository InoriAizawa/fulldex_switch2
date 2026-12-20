#include "../frontend/steamgrid_key.h"
#include <cassert>
#include <cstdio>
#include <string>

static int responseStatus = 200;
static std::string responseBody = "{ \"success\" : true, \"data\": [] }";
namespace Achievements {
bool HttpRequest(const HttpCall& req, int& status, std::string& body, std::string&) {
    assert(req.url == "https://www.steamgriddb.com/api/v2/search/autocomplete/Pokemon");
    assert(!req.followRedirects && req.headers.size() == 1);
    assert(req.headers[0] == "Authorization: Bearer test-key");
    status = responseStatus; body = responseBody; return true;
}
}
int main(int argc, char** argv) {
    assert(argc == 2);
    const std::string file = std::string(argv[1]) + "/key";
    std::string key, message;
    assert(!SteamGridKey::Read(file, key));
    assert(!SteamGridKey::Save(file, "bad\nheader"));
    assert(SteamGridKey::Save(file, "test-key"));
    assert(SteamGridKey::Read(file, key) && key == "test-key");
    assert(SteamGridKey::Verify(key, message) && message == "STEAMGRIDDB KEY VERIFIED");
    responseStatus = 401;
    assert(!SteamGridKey::Verify(key, message) && message == "STEAMGRIDDB REJECTED THE KEY");
    responseStatus = 200; responseBody = "{\"success\":false}";
    assert(!SteamGridKey::Verify(key, message));
    assert(SteamGridKey::Save(file, "replacement-key"));
    assert(SteamGridKey::Read(file, key) && key == "replacement-key");
    assert(SteamGridKey::Save(file, ""));
    assert(!SteamGridKey::Read(file, key));
    std::puts("SteamGridDB key handling and verification request passed.");
}
