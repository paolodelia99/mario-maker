#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <initializer_list>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "ECS.h"
#include "Components.h"
#include "TestWorld.h"
#include "GameMap.h"
#include "Constants.h"
#include "Log.h"
#include "renderers/TextureId.h"
#include "systems/PortalSystem.h"

namespace {

struct LoadedTmx {
    ECS::World* world = ECS::World::createWorld();
    GameMap map;
    explicit LoadedTmx(const std::string& path) : map(path) { map.loadMap(world, false); }
    ~LoadedTmx() { world->destroyWorld(); }
    LoadedTmx(const LoadedTmx&) = delete;
    LoadedTmx& operator=(const LoadedTmx&) = delete;
};

std::string assetMapPath(const std::string& file) {
    return std::string(MARIO_MAKER_ASSETS_DIR) + "/maps/" + file;
}

std::string expectedAbsoluteMapPath(const std::string& file) {
    return std::filesystem::absolute(assetMapPath(file)).lexically_normal().string();
}

std::map<std::string, std::unique_ptr<LoadedTmx>> loadAllWorlds() {
    std::map<std::string, std::unique_ptr<LoadedTmx>> loaded;
    for (const char* file : {"world_1_1.tmx", "world_1_2.tmx", "world_1_3.tmx"}) {
        loaded.emplace(file, std::make_unique<LoadedTmx>(assetMapPath(file)));
    }
    return loaded;
}

std::vector<Rectangle> staticSolidBoxes(ECS::World* world) {
    std::vector<Rectangle> solids;
    for (ECS::Entity* ent : world->each<SolidComponent>()) {
        if (ent->has<TileComponent>() && ent->has<AABBComponent>()) {
            solids.push_back(ent->get<AABBComponent>()->collisionBox_);
        }
    }
    return solids;
}

float overlapArea(const Rectangle& a, const Rectangle& b) {
    const float overlapW = std::min(a.x + a.width, b.x + b.width) - std::max(a.x, b.x);
    const float overlapH = std::min(a.y + a.height, b.y + b.height) - std::max(a.y, b.y);
    if (overlapW <= 0.0f || overlapH <= 0.0f) {
        return 0.0f;
    }
    return overlapW * overlapH;
}

float totalOverlapArea(const Rectangle& rect, const std::vector<Rectangle>& solids) {
    float total = 0.0f;
    for (const Rectangle& solid : solids) {
        total += overlapArea(rect, solid);
    }
    return total;
}

void expectSingleMapBasics(LoadedTmx& tmx,
                           const std::string& expectedNextFile,
                           int expectedWidth,
                           int expectedHeight,
                           float expectedSpawnX,
                           float expectedSpawnY) {
    EXPECT_TRUE(tmx.map.isMapLoaded());
    EXPECT_EQ(tmx.map.getWidth(), expectedWidth);
    EXPECT_EQ(tmx.map.getHeight(), expectedHeight);
    EXPECT_EQ(tmx.map.getPixelWidth(), expectedWidth * GAME_TILE_SIZE);
    EXPECT_EQ(tmx.map.getPixelHeight(), expectedHeight * GAME_TILE_SIZE);

    const Vector2 spawn = tmx.map.getSpawnPositionP1();
    EXPECT_FLOAT_EQ(spawn.x, expectedSpawnX);
    EXPECT_FLOAT_EQ(spawn.y, expectedSpawnY);

    int propertiesCount = 0;
    std::string nextMap;
    for (ECS::Entity* ent : tmx.world->each<MapPropertiesComponent>()) {
        ++propertiesCount;
        nextMap = ent->get<MapPropertiesComponent>()->nextMap;
    }
    EXPECT_EQ(propertiesCount, 1);

    const std::string expectedNext = expectedNextFile.empty()
            ? std::string()
            : expectedAbsoluteMapPath(expectedNextFile);
    EXPECT_EQ(nextMap, expectedNext);
    if (!expectedNext.empty()) {
        EXPECT_TRUE(std::filesystem::path(nextMap).is_absolute());
        EXPECT_TRUE(std::filesystem::exists(nextMap));
    }
}

Rectangle tileRect(int x, int y, int w, int h) {
    const float tile = static_cast<float>(GAME_TILE_SIZE);
    return Rectangle{x * tile, y * tile, w * tile, h * tile};
}

const std::map<std::string, std::vector<Rectangle>>& expectedCameraRegionsByMap() {
    static const std::map<std::string, std::vector<Rectangle>> regions{
            {"world_1_1.tmx", {tileRect(0, 0, 211, 15), tileRect(48, 15, 16, 15)}},
            {"world_1_2.tmx", {tileRect(0, 0, 16, 15), tileRect(0, 17, 192, 13),
                               tileRect(157, 0, 35, 15), tileRect(96, 30, 16, 15)}},
            {"world_1_3.tmx", {tileRect(0, 0, 164, 15)}},
    };
    return regions;
}

bool pointInRegion(float x, float y, const Rectangle& region) {
    return x >= region.x && x < region.x + region.width &&
           y >= region.y && y < region.y + region.height;
}

void expectPointCoveredOnce(const std::vector<Rectangle>& regions, float x, float y,
                            const std::string& label) {
    int matches = 0;
    for (const Rectangle& region : regions) {
        if (pointInRegion(x, y, region)) {
            ++matches;
        }
    }
    EXPECT_EQ(matches, 1) << label << " at (" << x << ", " << y << ")";
}

void expectCameraRegionsAndCoverage(LoadedTmx& tmx, const std::string& file) {
    const std::vector<Rectangle>& expected = expectedCameraRegionsByMap().at(file);
    std::vector<Rectangle> regions;
    int propertiesCount = 0;
    for (ECS::Entity* ent : tmx.world->each<MapPropertiesComponent>()) {
        ++propertiesCount;
        regions = ent->get<MapPropertiesComponent>()->cameraRegions;
    }
    EXPECT_EQ(propertiesCount, 1);
    ASSERT_EQ(regions.size(), expected.size());
    for (size_t i = 0; i < expected.size(); ++i) {
        EXPECT_FLOAT_EQ(regions[i].x, expected[i].x) << "region " << i;
        EXPECT_FLOAT_EQ(regions[i].y, expected[i].y) << "region " << i;
        EXPECT_FLOAT_EQ(regions[i].width, expected[i].width) << "region " << i;
        EXPECT_FLOAT_EQ(regions[i].height, expected[i].height) << "region " << i;
    }

    const Vector2 spawn = tmx.map.getSpawnPositionP1();
    const float spawnX = spawn.x * GAME_TILE_SIZE;
    const float spawnY = spawn.y * GAME_TILE_SIZE;
    expectPointCoveredOnce(regions, spawnX, spawnY, "default spawn point");
    expectPointCoveredOnce(regions, spawnX + 16.0f, spawnY + 16.0f,
                           "default spawn player center");

    for (ECS::Entity* ent : tmx.world->each<PortalComponent>()) {
        ASSERT_TRUE(ent->has<AABBComponent>());
        const Rectangle box = ent->get<AABBComponent>()->collisionBox_;
        const std::string id = ent->get<PortalComponent>()->id;
        expectPointCoveredOnce(regions, box.x + box.width / 2.0f,
                               box.y + box.height / 2.0f, "portal " + id + " center");
    }

    int poleCount = 0;
    for (ECS::Entity* ent : tmx.world->each<ObjectComponent>()) {
        if (ent->get<ObjectComponent>()->type != Object::Type::FINAL_FLAG_POLE) {
            continue;
        }
        ++poleCount;
        ASSERT_TRUE(ent->has<AABBComponent>());
        const Rectangle box = ent->get<AABBComponent>()->collisionBox_;
        expectPointCoveredOnce(regions, box.x + box.width / 2.0f,
                               box.y + box.height / 2.0f, "flagpole center");
        expectPointCoveredOnce(regions, box.x + box.width / 2.0f,
                               box.y + box.height, "flagpole base");
    }
    EXPECT_EQ(poleCount, 1);
}

int countQuestionBlocks(ECS::World* world) {
    int count = 0;
    for (ECS::Entity* ent : world->each<QuestionBlockComponent>()) {
        ++count;
        auto block = ent->get<QuestionBlockComponent>();
        EXPECT_TRUE(block->coin || block->superMarioMushroom || block->flameMushroom ||
                    block->oneUpMushroom || block->megaMushroom)
                << "question block " << count << " has no content flag";
    }
    return count;
}

int countCoinObjects(ECS::World* world) {
    int count = 0;
    for (ECS::Entity* ent : world->each<ObjectComponent>()) {
        if (ent->get<ObjectComponent>()->type == Object::Type::COIN) {
            ++count;
        }
    }
    return count;
}

struct EnemyCounts {
    int goomba = 0;
    int koopa = 0;
    int piranha = 0;
    int other = 0;

    int walking() const { return goomba + koopa; }
    int total() const { return goomba + koopa + piranha + other; }
};

EnemyCounts countEnemies(ECS::World* world) {
    EnemyCounts counts;
    for (ECS::Entity* ent : world->each<EnemyComponent>()) {
        switch (ent->get<EnemyComponent>()->type_) {
            case Enemy::GOOMBA:
                ++counts.goomba;
                break;
            case Enemy::KOOPA_TROOPA:
                ++counts.koopa;
                break;
            case Enemy::PIRANHA_PLANT:
                ++counts.piranha;
                break;
            default:
                ++counts.other;
                break;
        }
    }
    return counts;
}

void expectWalkingEnemiesSupported(ECS::World* world, const std::vector<Rectangle>& solids) {
    int walking = 0;
    for (ECS::Entity* ent : world->each<EnemyComponent>()) {
        auto enemy = ent->get<EnemyComponent>();
        if (enemy->type_ != Enemy::GOOMBA && enemy->type_ != Enemy::KOOPA_TROOPA) {
            continue;
        }
        ++walking;
        ASSERT_TRUE(ent->has<AABBComponent>()) << "walking enemy missing AABB";
        const Rectangle box = ent->get<AABBComponent>()->collisionBox_;
        const float overlap = totalOverlapArea(box, solids);
        EXPECT_NEAR(overlap, 0.0f, 1.0f)
                << "walking enemy at (" << box.x << ", " << box.y << ") overlaps solids";

        const float bottom = box.y + box.height;
        bool supported = false;
        for (const Rectangle& solid : solids) {
            const float horizontal = std::min(solid.x + solid.width, box.x + box.width) -
                                     std::max(solid.x, box.x);
            if (std::fabs(solid.y - bottom) <= 2.0f && horizontal > 0.0f) {
                supported = true;
                break;
            }
        }
        EXPECT_TRUE(supported)
                << "walking enemy at (" << box.x << ", " << box.y << ") has no solid support";
    }
    EXPECT_GT(walking, 0);
}

ECS::Entity* findFinalFlagPole(ECS::World* world) {
    ECS::Entity* pole = nullptr;
    int count = 0;
    for (ECS::Entity* ent : world->each<ObjectComponent>()) {
        if (ent->get<ObjectComponent>()->type != Object::Type::FINAL_FLAG_POLE) {
            continue;
        }
        ++count;
        pole = ent;
    }
    EXPECT_EQ(count, 1);
    if (pole == nullptr) {
        return nullptr;
    }
    EXPECT_TRUE(pole->has<AABBComponent>());
    EXPECT_TRUE(pole->has<PoleComponent>());
    EXPECT_TRUE(pole->has<SolidComponent>());
    if (pole->has<PoleComponent>()) {
        EXPECT_EQ(pole->get<PoleComponent>()->poleDir, Object::PoleDir::RIGHT);
    }
    return pole;
}

std::vector<ECS::Entity*> collectCastles(ECS::World* world) {
    std::vector<ECS::Entity*> castles;
    for (ECS::Entity* ent : world->each<ObjectComponent>()) {
        if (ent->get<ObjectComponent>()->type != Object::Type::CASTLE) {
            continue;
        }
        EXPECT_TRUE(ent->has<AABBComponent>());
        castles.push_back(ent);
    }
    return castles;
}

void expectPoleAndCastles(ECS::World* world, int expectedCastleCount) {
    ECS::Entity* pole = findFinalFlagPole(world);
    ASSERT_NE(pole, nullptr);
    ASSERT_TRUE(pole->has<AABBComponent>());
    const float poleLeft = pole->get<AABBComponent>()->left();

    const std::vector<ECS::Entity*> castles = collectCastles(world);
    EXPECT_EQ(static_cast<int>(castles.size()), expectedCastleCount);

    int castlesRightOfPole = 0;
    for (ECS::Entity* castle : castles) {
        if (!castle->has<AABBComponent>()) {
            continue;
        }
        const Rectangle box = castle->get<AABBComponent>()->collisionBox_;
        if (box.x > poleLeft) {
            ++castlesRightOfPole;
            EXPECT_NEAR(box.y + box.height, 13.0f * GAME_TILE_SIZE, 0.5f);
        }
    }
    EXPECT_EQ(castlesRightOfPole, 1);
}

void expectLifts(ECS::World* world, int expectedLifts) {
    int lifts = 0;
    for (ECS::Entity* ent : world->each<LiftComponent>()) {
        ++lifts;
        EXPECT_TRUE(ent->has<AABBComponent>());
        EXPECT_TRUE(ent->has<SolidComponent>());
        EXPECT_FALSE(ent->has<TileComponent>());
        EXPECT_FALSE(ent->has<KineticComponent>());
        EXPECT_FALSE(ent->has<GravityComponent>());
        if (ent->has<ObjectComponent>()) {
            EXPECT_EQ(ent->get<ObjectComponent>()->type, Object::Type::MOVING_PLATFORM);
        } else {
            ADD_FAILURE() << "lift missing ObjectComponent";
        }
        ASSERT_TRUE(ent->has<TextureComponent>()) << "lift missing TextureComponent";
        const TextureId texture = ent->get<TextureComponent>()->textureId_;
        EXPECT_TRUE(texture == TextureId::LIFT_3 || texture == TextureId::LIFT_4);
    }
    EXPECT_EQ(lifts, expectedLifts);
}

std::map<std::string, ECS::Entity*> collectPortals(ECS::World* world) {
    std::map<std::string, ECS::Entity*> byId;
    for (ECS::Entity* ent : world->each<PortalComponent>()) {
        auto portal = ent->get<PortalComponent>();
        EXPECT_FALSE(portal->id.empty()) << "portal with empty id";
        EXPECT_TRUE(ent->has<AABBComponent>()) << portal->id;
        EXPECT_FALSE(ent->has<SolidComponent>()) << portal->id;
        EXPECT_FALSE(ent->has<TileComponent>()) << portal->id;
        EXPECT_FALSE(ent->has<TextureComponent>()) << portal->id;
        const auto result = byId.emplace(portal->id, ent);
        EXPECT_TRUE(result.second) << "duplicate portal id: " << portal->id;
    }
    return byId;
}

void expectPortalsExist(const std::map<std::string, ECS::Entity*>& portalsById,
                        const std::vector<std::string>& requiredIds) {
    for (const std::string& id : requiredIds) {
        EXPECT_NE(portalsById.find(id), portalsById.end()) << "missing portal " << id;
    }
}

void expectWarpPipesTargetWorld13(const std::map<std::string, ECS::Entity*>& portalsById) {
    for (const char* id : {"warp_pipe_4", "warp_pipe_3", "warp_pipe_2"}) {
        auto it = portalsById.find(id);
        ASSERT_NE(it, portalsById.end()) << "missing warp portal " << id;
        auto portal = it->second->get<PortalComponent>();
        EXPECT_TRUE(portal->trigger) << id;
        EXPECT_EQ(std::filesystem::path(portal->targetMap).filename().string(),
                  "world_1_3.tmx") << id;
    }
}

const std::vector<std::string>& world12RequiredPortalIds() {
    static const std::vector<std::string> ids{
            "pipe_a_enter", "pipe_b_enter", "bonus_b_c_exit", "pipe_d_enter",
            "warp_zone_shortcut", "warp_pipe_4", "warp_pipe_3", "warp_pipe_2"};
    return ids;
}

struct ExpectedPipe {
    float x;
    float y;
    float width;
    float height;
    bool piranha;
};

ExpectedPipe pipeSpec(float xTile, float yTile, float widthTiles, float heightTiles,
                      bool piranha) {
    const float tile = static_cast<float>(GAME_TILE_SIZE);
    return ExpectedPipe{xTile * tile, yTile * tile, widthTiles * tile, heightTiles * tile,
                        piranha};
}

const std::map<std::string, std::vector<ExpectedPipe>>& expectedPipesByMap() {
    static const std::map<std::string, std::vector<ExpectedPipe>> pipes{
            {"world_1_1.tmx", {
                pipeSpec(28, 11, 2, 2, true),
                pipeSpec(38, 10, 2, 3, true),
                pipeSpec(46, 9, 2, 4, true),
                pipeSpec(57, 9, 2, 4, false),
                pipeSpec(163, 11, 2, 2, false),
                pipeSpec(179, 11, 2, 2, true),
                pipeSpec(61, 26, 3, 2, false),
            }},
            {"world_1_2.tmx", {
                pipeSpec(10, 11, 2, 2, false),
                pipeSpec(12, 9, 2, 4, false),
                pipeSpec(103, 25, 2, 3, false),
                pipeSpec(109, 24, 2, 4, false),
                pipeSpec(115, 26, 2, 2, false),
                pipeSpec(109, 41, 3, 2, false),
                pipeSpec(166, 23, 2, 2, false),
                pipeSpec(168, 17, 2, 8, false),
                pipeSpec(160, 11, 2, 2, false),
                pipeSpec(178, 25, 2, 3, false),
                pipeSpec(182, 25, 2, 3, false),
                pipeSpec(186, 25, 2, 3, false),
            }},
            {"world_1_3.tmx", {}},
    };
    return pipes;
}

void expectPipesAndPiranhas(ECS::World* world,
                            const std::vector<ExpectedPipe>& expectedPipes) {
    std::vector<Rectangle> pipeBoxes;
    for (ECS::Entity* ent : world->each<PipeComponent, AABBComponent>()) {
        EXPECT_TRUE(ent->has<SolidComponent>()) << "pipe missing SolidComponent";
        EXPECT_TRUE(ent->has<TileComponent>()) << "pipe missing TileComponent";
        pipeBoxes.push_back(ent->get<AABBComponent>()->collisionBox_);
    }
    ASSERT_EQ(pipeBoxes.size(), expectedPipes.size());

    std::vector<bool> matched(expectedPipes.size(), false);
    for (const Rectangle& box : pipeBoxes) {
        bool found = false;
        for (size_t i = 0; i < expectedPipes.size(); ++i) {
            const ExpectedPipe& expected = expectedPipes[i];
            if (!matched[i] &&
                box.x == expected.x && box.y == expected.y &&
                box.width == expected.width && box.height == expected.height) {
                matched[i] = true;
                found = true;
                break;
            }
        }
        EXPECT_TRUE(found) << "unexpected pipe AABB at (" << box.x << ", " << box.y
                           << ", " << box.width << ", " << box.height << ")";
    }
    for (size_t i = 0; i < expectedPipes.size(); ++i) {
        EXPECT_TRUE(matched[i]) << "missing expected pipe AABB at ("
                                << expectedPipes[i].x << ", " << expectedPipes[i].y
                                << ", " << expectedPipes[i].width << ", "
                                << expectedPipes[i].height << ")";
    }

    std::vector<ECS::Entity*> piranhas;
    for (ECS::Entity* ent : world->each<EnemyComponent>()) {
        if (ent->get<EnemyComponent>()->type_ != Enemy::PIRANHA_PLANT) {
            continue;
        }
        ASSERT_TRUE(ent->has<AABBComponent>()) << "piranha plant missing AABB";
        piranhas.push_back(ent);
    }

    const float piranhaWidth = static_cast<float>(GAME_TILE_SIZE);
    const float piranhaHeight = piranhaWidth * 1.5f;
    const auto isUnderPipe = [piranhaWidth, piranhaHeight](
            const Rectangle& piranhaBox, const ExpectedPipe& pipe) {
        return piranhaBox.width == piranhaWidth &&
               piranhaBox.height == piranhaHeight &&
               piranhaBox.x + piranhaWidth / 2.0f == pipe.x + pipe.width / 2.0f &&
               piranhaBox.y == pipe.y + piranhaHeight;
    };

    int expectedPiranhas = 0;
    for (const ExpectedPipe& pipe : expectedPipes) {
        if (!pipe.piranha) {
            continue;
        }
        ++expectedPiranhas;
        int attached = 0;
        for (ECS::Entity* ent : piranhas) {
            if (isUnderPipe(ent->get<AABBComponent>()->collisionBox_, pipe)) {
                ++attached;
            }
        }
        EXPECT_EQ(attached, 1) << "expected one piranha plant under pipe at ("
                               << pipe.x << ", " << pipe.y << ")";
    }
    EXPECT_EQ(static_cast<int>(piranhas.size()), expectedPiranhas);

    for (ECS::Entity* ent : piranhas) {
        const Rectangle box = ent->get<AABBComponent>()->collisionBox_;
        bool attached = false;
        for (const ExpectedPipe& pipe : expectedPipes) {
            if (pipe.piranha && isUnderPipe(box, pipe)) {
                attached = true;
                break;
            }
        }
        EXPECT_TRUE(attached) << "piranha plant AABB at (" << box.x << ", " << box.y
                              << ") is not centered under an expected piranha pipe";
    }
}

void expectPortalGraphResolves(LoadedTmx& tmx,
                               const std::map<std::string, ECS::Entity*>& portalsById,
                               bool loadTargetMaps) {
    std::map<std::string, std::unique_ptr<LoadedTmx>> targetMaps;
    for (ECS::Entity* ent : tmx.world->each<PortalComponent>()) {
        auto portal = ent->get<PortalComponent>();
        if (!portal->trigger) {
            continue;
        }
        if (portal->targetMap.empty()) {
            EXPECT_FALSE(portal->targetPortalId.empty()) << portal->id;
            auto targetIt = portalsById.find(portal->targetPortalId);
            if (targetIt == portalsById.end()) {
                ADD_FAILURE() << portal->id << " targets missing intra-map portal "
                              << portal->targetPortalId;
                continue;
            }
            auto target = targetIt->second->get<PortalComponent>();
            EXPECT_FALSE(target->trigger)
                    << "intra-map target " << portal->targetPortalId
                    << " of " << portal->id << " must not be a trigger";
        } else {
            EXPECT_TRUE(std::filesystem::exists(portal->targetMap))
                    << portal->id << " target map missing: " << portal->targetMap;
            if (!loadTargetMaps) {
                continue;
            }
            auto cacheIt = targetMaps.find(portal->targetMap);
            if (cacheIt == targetMaps.end()) {
                if (!std::filesystem::exists(portal->targetMap)) {
                    continue;
                }
                cacheIt = targetMaps.emplace(
                        portal->targetMap,
                        std::make_unique<LoadedTmx>(portal->targetMap)).first;
            }
            if (!portal->targetPortalId.empty()) {
                bool found = false;
                for (ECS::Entity* targetEnt :
                     cacheIt->second->world->each<PortalComponent>()) {
                    if (targetEnt->get<PortalComponent>()->id == portal->targetPortalId) {
                        found = true;
                        break;
                    }
                }
                EXPECT_TRUE(found) << portal->id << " target portal "
                                   << portal->targetPortalId << " missing in "
                                   << portal->targetMap;
            }
        }
    }
}

void expectArrivalAndTriggerGeometryClear(LoadedTmx& tmx) {
    const std::vector<Rectangle> solids = staticSolidBoxes(tmx.world);

    const Vector2 spawn = tmx.map.getSpawnPositionP1();
    const Rectangle spawnRect{spawn.x * GAME_TILE_SIZE,
                              spawn.y * GAME_TILE_SIZE,
                              static_cast<float>(GAME_TILE_SIZE),
                              static_cast<float>(GAME_TILE_SIZE)};
    EXPECT_NEAR(totalOverlapArea(spawnRect, solids), 0.0f, 1e-4f)
            << "default spawn overlaps static solid";

    for (ECS::Entity* ent : tmx.world->each<PortalComponent>()) {
        ASSERT_TRUE(ent->has<AABBComponent>()) << "portal missing AABB";
        auto box = ent->get<AABBComponent>();
        auto portal = ent->get<PortalComponent>();
        if (!portal->trigger) {
            const Rectangle arrival = computeArrivalPlayerRect(box.get(), portal.get(), 32, 32);
            EXPECT_NEAR(totalOverlapArea(arrival, solids), 0.0f, 1e-4f)
                    << portal->id << " arrival overlaps static solid";
            if (portal->exitMode == "emerge") {
                EXPECT_FLOAT_EQ(arrival.y + arrival.height, box->bottom())
                        << portal->id << " emerge arrival bottom must equal marker bottom";
                bool supported = false;
                for (const Rectangle& solid : solids) {
                    const float horizontal =
                            std::min(solid.x + solid.width, arrival.x + arrival.width) -
                            std::max(solid.x, arrival.x);
                    if (std::fabs(solid.y - (arrival.y + arrival.height)) <= 1.0f &&
                        horizontal > 0.0f) {
                        supported = true;
                        break;
                    }
                }
                EXPECT_TRUE(supported) << portal->id
                                       << " emerge arrival has no pipe/static support beneath";
            }
        } else {
            const Rectangle trigger = box->collisionBox_;
            const float triggerArea = trigger.width * trigger.height;
            ASSERT_GT(triggerArea, 0.0f) << portal->id;
            const float ratio = totalOverlapArea(trigger, solids) / triggerArea;
            EXPECT_LT(ratio, 0.5f)
                    << portal->id << " trigger solid overlap ratio " << ratio;
        }
    }
}

class World1Maps : public ::testing::Test {
protected:
    static void SetUpTestSuite() { Log::init(); }
    static void TearDownTestSuite() { Log::shutdown(); }
};

} // namespace

TEST_F(World1Maps, DimensionsSpawnAndNextMapMatchSpec) {
    auto loaded = loadAllWorlds();
    struct Expected {
        const char* file;
        int width;
        int height;
        float spawnX;
        float spawnY;
        const char* next;
    };
    const Expected expected[] = {
            {"world_1_1.tmx", 211, 30, 3.0f, 12.0f, "world_1_2.tmx"},
            {"world_1_2.tmx", 192, 45, 6.0f, 12.0f, "world_1_3.tmx"},
            {"world_1_3.tmx", 164, 15, 6.0f, 12.0f, ""},
    };
    for (const Expected& e : expected) {
        SCOPED_TRACE(e.file);
        LoadedTmx& tmx = *loaded.at(e.file);
        expectSingleMapBasics(tmx, e.next, e.width, e.height, e.spawnX, e.spawnY);
    }
}

TEST_F(World1Maps, CameraRegionsMatchExpectedRectsAndCoverGameplayPoints) {
    auto loaded = loadAllWorlds();
    for (const auto& entry : loaded) {
        SCOPED_TRACE(entry.first);
        expectCameraRegionsAndCoverage(*entry.second, entry.first);
    }
}

TEST_F(World1Maps, BlockCoinEnemyAndPiranhaCountsMatchSpec) {
    auto loaded = loadAllWorlds();
    struct Expected {
        const char* file;
        int questionBlocks;
        int coins;
        int walkingEnemies;
        bool walkingAtLeast;
        int piranhaEnemies;
        int totalEnemies;
    };
    const Expected expected[] = {
            {"world_1_1.tmx", 14, 19, 16, false, 4, 20},
            {"world_1_2.tmx", 5, 34, 15, false, 0, -1},
            {"world_1_3.tmx", 1, 23, 11, true, 0, -1},
    };
    for (const Expected& e : expected) {
        SCOPED_TRACE(e.file);
        LoadedTmx& tmx = *loaded.at(e.file);
        EXPECT_EQ(countQuestionBlocks(tmx.world), e.questionBlocks);
        EXPECT_EQ(countCoinObjects(tmx.world), e.coins);

        const EnemyCounts enemies = countEnemies(tmx.world);
        EXPECT_EQ(enemies.other, 0);
        EXPECT_EQ(enemies.piranha, e.piranhaEnemies);
        if (e.walkingAtLeast) {
            EXPECT_GE(enemies.walking(), e.walkingEnemies);
        } else {
            EXPECT_EQ(enemies.walking(), e.walkingEnemies);
        }
        if (e.totalEnemies >= 0) {
            EXPECT_EQ(enemies.total(), e.totalEnemies);
        }
        expectPipesAndPiranhas(tmx.world, expectedPipesByMap().at(e.file));
        expectWalkingEnemiesSupported(tmx.world, staticSolidBoxes(tmx.world));
    }
}

TEST_F(World1Maps, FlagPoleAndCastlePlacementPerMap) {
    auto loaded = loadAllWorlds();
    const std::map<std::string, int> expectedCastles{
            {"world_1_1.tmx", 1}, {"world_1_2.tmx", 2}, {"world_1_3.tmx", 2}};
    for (const auto& entry : loaded) {
        SCOPED_TRACE(entry.first);
        expectPoleAndCastles(entry.second->world, expectedCastles.at(entry.first));
    }
}

TEST_F(World1Maps, PortalsAreNonSolidAndGraphTargetsResolve) {
    auto loaded = loadAllWorlds();
    const std::map<std::string, int> expectedPortalCounts{
            {"world_1_1.tmx", 4}, {"world_1_2.tmx", 13}, {"world_1_3.tmx", 0}};

    std::map<std::string, std::map<std::string, ECS::Entity*>> portalsByMap;
    for (const auto& entry : loaded) {
        SCOPED_TRACE(entry.first);
        auto byId = collectPortals(entry.second->world);
        EXPECT_EQ(static_cast<int>(byId.size()), expectedPortalCounts.at(entry.first));
        expectPortalGraphResolves(*entry.second, byId, true);
        portalsByMap.emplace(entry.first, std::move(byId));
    }

    {
        const auto& portals = portalsByMap.at("world_1_1.tmx");
        expectPortalsExist(portals, {"pipe_a_enter", "bonus_b_exit"});
        for (const char* id : {"pipe_a_enter", "bonus_b_exit"}) {
            auto it = portals.find(id);
            ASSERT_NE(it, portals.end()) << id;
            EXPECT_TRUE(it->second->get<PortalComponent>()->trigger) << id;
        }
    }
    {
        const auto& portals = portalsByMap.at("world_1_2.tmx");
        expectPortalsExist(portals, world12RequiredPortalIds());
        expectWarpPipesTargetWorld13(portals);
    }
}

TEST_F(World1Maps, AllArrivalRectsAndDefaultSpawnsAreSolidFreeAndTriggersClear) {
    auto loaded = loadAllWorlds();
    for (const auto& entry : loaded) {
        SCOPED_TRACE(entry.first);
        expectArrivalAndTriggerGeometryClear(*entry.second);
    }
}

TEST_F(World1Maps, StandaloneWorld12MapLoadsAndValidates) {
    LoadedTmx tmx(assetMapPath("world_1_2.tmx"));
    expectSingleMapBasics(tmx, "world_1_3.tmx", 192, 45, 6.0f, 12.0f);
    expectCameraRegionsAndCoverage(tmx, "world_1_2.tmx");

    for (int row = 0; row < 15; ++row) {
        for (int col = 16; col <= 21; ++col) {
            EXPECT_EQ(tmx.map.getBackgroundLayer()[col][row], 613u)
                    << "sky padding at (" << col << ", " << row << ")";
            EXPECT_EQ(tmx.map.getGraphicsLayer()[col][row], 0u)
                    << "graphics padding at (" << col << ", " << row << ")";
        }
    }

    EXPECT_EQ(countQuestionBlocks(tmx.world), 5);
    EXPECT_EQ(countCoinObjects(tmx.world), 34);

    const EnemyCounts enemies = countEnemies(tmx.world);
    EXPECT_EQ(enemies.other, 0);
    EXPECT_EQ(enemies.walking(), 15);
    EXPECT_EQ(enemies.piranha, 0);
    expectPipesAndPiranhas(tmx.world, expectedPipesByMap().at("world_1_2.tmx"));
    expectWalkingEnemiesSupported(tmx.world, staticSolidBoxes(tmx.world));

    expectPoleAndCastles(tmx.world, 2);
    expectLifts(tmx.world, 4);

    const auto portalsById = collectPortals(tmx.world);
    EXPECT_EQ(portalsById.size(), 13u);
    expectPortalsExist(portalsById, world12RequiredPortalIds());
    expectWarpPipesTargetWorld13(portalsById);
    expectPortalGraphResolves(tmx, portalsById, false);
    expectArrivalAndTriggerGeometryClear(tmx);
}

TEST_F(World1Maps, StandaloneWorld13MapLoadsAndValidates) {
    LoadedTmx tmx(assetMapPath("world_1_3.tmx"));
    expectSingleMapBasics(tmx, "", 164, 15, 6.0f, 12.0f);
    expectCameraRegionsAndCoverage(tmx, "world_1_3.tmx");

    EXPECT_EQ(countQuestionBlocks(tmx.world), 1);
    EXPECT_EQ(countCoinObjects(tmx.world), 23);

    const EnemyCounts enemies = countEnemies(tmx.world);
    EXPECT_EQ(enemies.other, 0);
    EXPECT_GE(enemies.walking(), 11);
    EXPECT_EQ(enemies.piranha, 0);
    expectPipesAndPiranhas(tmx.world, expectedPipesByMap().at("world_1_3.tmx"));
    expectWalkingEnemiesSupported(tmx.world, staticSolidBoxes(tmx.world));

    expectPoleAndCastles(tmx.world, 2);
    expectLifts(tmx.world, 4);

    const auto portalsById = collectPortals(tmx.world);
    EXPECT_TRUE(portalsById.empty());
    expectPortalGraphResolves(tmx, portalsById, false);
    expectArrivalAndTriggerGeometryClear(tmx);
}

TEST_F(World1Maps, World13TrunksArePassThroughWhileCanopyTopsStaySolid) {
    LoadedTmx tmx(assetMapPath("world_1_3.tmx"));
    auto solidAt = [&](int col, int row) {
        const Rectangle cell = tileRect(col, row, 1, 1);
        for (const Rectangle& solid : staticSolidBoxes(tmx.world)) {
            if (overlapArea(cell, solid) > 0.0f) return true;
        }
        return false;
    };
    // Canopy samples stay solid and rendered.
    EXPECT_TRUE(solidAt(40, 4));
    EXPECT_TRUE(solidAt(41, 4));
    EXPECT_TRUE(solidAt(46, 4));
    // Trunk (`stem`) samples are background decoration only, not colliders.
    EXPECT_FALSE(solidAt(41, 5));
    EXPECT_FALSE(solidAt(19, 13));
    EXPECT_FALSE(solidAt(19, 14));
    EXPECT_FALSE(solidAt(25, 12));
}
