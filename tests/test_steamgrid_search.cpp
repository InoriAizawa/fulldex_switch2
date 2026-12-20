#include "../frontend/steamgrid_search.h"
#include <cassert>
#include <cstdio>
static int call = 0;
namespace Achievements {
bool HttpRequest(const HttpCall& req, int& status, std::string& body, std::string&) {
    assert(!req.followRedirects);
    ++call; status = 200;
    if (call == 1) {
        assert(req.url == "https://www.steamgriddb.com/api/v2/search/autocomplete/Pokemon%20Y");
        assert(req.headers.size() == 1 && req.headers[0] == "Authorization: Bearer test-key");
        body = R"({"success":true,"data":[{"id":36245,"name":"Pok\u00e9mon Y","score":-1.5}]})";
    } else if (call == 2) {
        assert(req.url.find("/grids/game/36245?") != std::string::npos);
        assert(req.headers.size() == 1);
        body = R"({"success":true,"data":[{"id":123,"url":"https://cdn2.steamgriddb.com/grid/a.png","width":600,"height":900,"author":{"name":"Artist"}},{"id":124,"url":"https://evil.example/a.png"}]})";
    } else {
        assert(req.url == "https://cdn2.steamgriddb.com/grid/a.png");
        assert(req.headers.empty());
        body = "image";
    }
    return true;
}
}
int main() {
    assert(SteamGrid::SearchName("Y", false) == "Pokemon Y");
    assert(SteamGrid::SearchName("Emerald", false) == "Pokemon Emerald");
    assert(SteamGrid::SearchName("Pokemon Y", false) == "Pokemon Y");
    assert(SteamGrid::SearchName("Pok\xc3\xa9mon Y", false) == "Pok\xc3\xa9mon Y");
    assert(SteamGrid::SearchName("Radical Red", true) == "Radical Red");
    std::vector<SteamGrid::Game> games;
    std::vector<SteamGrid::Image> images;
    std::string error, bytes;
    assert(SteamGrid::Search("test-key", "Pokemon Y", games, error));
    assert(games.size() == 1 && games[0].id == 36245 && games[0].name == "Pok\xc3\xa9mon Y");
    assert(SteamGrid::Grids("test-key", games[0].id, images, error));
    assert(images.size() == 1 && images[0].author == "Artist" && images[0].width == 600);
    assert(SteamGrid::Download(images[0], bytes, error) && bytes == "image");
    SteamGrid::Value invalid;
    assert(!SteamGrid::Parse("{\"success\":true} trailing", invalid));
    assert(!SteamGrid::Parse("{\"bad\":\"\\uXXXX\"}", invalid));
    std::puts("SteamGridDB search, selection data, and credential separation passed.");
}
