#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "ECS.h"
#include "Components.h"
#include "TestWorld.h"
#include "GameMap.h"
#include "Log.h"

namespace {

std::string uniqueFixturePath(const std::string& tag) {
    static std::atomic<int> counter{0};
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const std::string filename = "mario_maker_gamemap_" + tag + "_" +
            std::to_string(stamp) + "_" + std::to_string(counter++) + ".tmx";
    return (std::filesystem::temp_directory_path() / filename).string();
}

void writeFixtureTmx(const std::string& path, const std::string& extraMapProps,
                     const std::string& portalXml, const std::string& extraObjects) {
    std::string csv;
    for (int row = 0; row < 15; ++row) {
        for (int col = 0; col < 20; ++col) {
            csv += "0";
            if (col < 19 || row < 14) csv += ",";
        }
        csv += "\n";
    }

    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        throw std::runtime_error("Failed to create fixture TMX: " + path);
    }

    out << R"XML(<?xml version="1.0" encoding="UTF-8"?>
<map version="1.4" tiledversion="1.4.1" orientation="orthogonal" renderorder="right-down" width="20" height="15" tilewidth="16" tileheight="16" infinite="0" nextlayerid="10" nextobjectid="40">
 <properties>
  <property name="spawn_mario_x" type="int" value="2"/>
  <property name="spawn_mario_y" type="int" value="10"/>
)XML" << extraMapProps << R"XML( </properties>
 <tileset firstgid="1" name="mapTiles-2" tilewidth="16" tileheight="16" tilecount="812" columns="29">
  <image source="../tilesets/tiles-2.png" width="464" height="448"/>
 </tileset>
 <layer id="1" name="background" width="20" height="15">
  <data encoding="csv">
)XML" << csv << R"XML(</data>
 </layer>
 <layer id="2" name="graphics" width="20" height="15">
  <data encoding="csv">
)XML" << csv << R"XML(</data>
 </layer>
 <objectgroup id="3" name="ground">
  <object id="1" x="0" y="224" width="320" height="16"/>
 </objectgroup>
 <objectgroup id="4" name="pipes">
  <object id="2" x="64" y="176" width="32" height="48">
   <properties>
    <property name="has_piranha_plant" type="bool" value="true"/>
   </properties>
  </object>
 </objectgroup>
 <objectgroup id="5" name="question_block">
  <object id="3" x="32" y="128" width="16" height="16">
   <properties>
    <property name="coins" type="bool" value="true"/>
   </properties>
  </object>
 </objectgroup>
 <objectgroup id="6" name="objects">
  <object id="4" x="288" y="192" width="16" height="16">
   <properties>
    <property name="type" type="string" value="FINAL_FLAG_POLE"/>
    <property name="left" type="bool" value="false"/>
   </properties>
  </object>
)XML" << extraObjects << R"XML( </objectgroup>
 <objectgroup id="7" name="portals">
)XML" << portalXml << R"XML( </objectgroup>
</map>
)XML";
}

class TempFixture {
public:
    explicit TempFixture(const std::string& tag) : path_(uniqueFixturePath(tag)) {}

    ~TempFixture() {
        std::error_code ec;
        std::filesystem::remove(path_, ec);
    }

    TempFixture(const TempFixture&) = delete;
    TempFixture& operator=(const TempFixture&) = delete;

    const std::string& path() const { return path_; }

    std::string fileName() const {
        return std::filesystem::path(path_).filename().string();
    }

    void write(const std::string& extraMapProps = "", const std::string& portalXml = "",
               const std::string& extraObjects = "") const {
        writeFixtureTmx(path_, extraMapProps, portalXml, extraObjects);
    }

private:
    std::string path_;
};

ECS::Entity* findPortalById(ECS::World* world, const std::string& id) {
    for (ECS::Entity* ent : world->each<PortalComponent>()) {
        if (ent->get<PortalComponent>()->id == id) {
            return ent;
        }
    }
    return nullptr;
}

std::string resolvedSibling(const std::string& fixturePath, const std::string& name) {
    return (std::filesystem::path(fixturePath).parent_path() / name).lexically_normal().string();
}

class GameMapTest : public ::testing::Test {
protected:
    static void SetUpTestSuite() { Log::init(); }
    static void TearDownTestSuite() { Log::shutdown(); }
};

} // namespace

TEST_F(GameMapTest, ResolveMapPathRules) {
    EXPECT_EQ(resolveMapPath("/a/maps/w1.tmx", ""), "");
    EXPECT_EQ(resolveMapPath("/a/maps/w1.tmx", "w2.tmx"), "/a/maps/w2.tmx");
    EXPECT_EQ(resolveMapPath("/a/maps/w1.tmx", "../other/w2.tmx"), "/a/other/w2.tmx");
    EXPECT_EQ(resolveMapPath("/a/maps/w1.tmx", "/x/y.tmx"), "/x/y.tmx");

    const std::string expectedRelativeCurrent =
            (std::filesystem::current_path() / "maps" / "w2.tmx").lexically_normal().string();
    EXPECT_EQ(resolveMapPath("maps/w1.tmx", "w2.tmx"), expectedRelativeCurrent);
}

TEST_F(GameMapTest, HeadlessLoadCreatesNonSolidPortalsAndResolvedMaps) {
    WorldScope scope;
    TempFixture fixture("headless");
    const std::string portalXml =
            R"XML(  <object id="10" name="in" x="128" y="180" width="32" height="12">
   <properties>
    <property name="id" type="string" value="in"/>
    <property name="target_portal" type="string" value="out"/>
    <property name="direction" type="string" value="down"/>
   </properties>
  </object>
  <object id="11" name="out" x="192" y="180" width="32" height="16">
   <properties>
    <property name="id" type="string" value="out"/>
    <property name="trigger" type="bool" value="false"/>
    <property name="exit_mode" type="string" value="emerge"/>
    <property name="exit_direction" type="string" value="up"/>
    <property name="target_map" type="string" value="other.tmx"/>
   </properties>
  </object>
  <object id="12" name="self" x="256" y="180" width="32" height="16">
   <properties>
    <property name="id" type="string" value="self"/>
    <property name="target_map" type="string" value=")XML" + fixture.fileName() + R"XML("/>
   </properties>
  </object>
)XML";
    const std::string extraMapProps =
            R"XML(  <property name="next_map" type="string" value="next_world.tmx"/>
)XML";
    fixture.write(extraMapProps, portalXml);

    GameMap map(fixture.path());
    map.loadMap(scope.world, false);

    EXPECT_TRUE(map.isMapLoaded());
    EXPECT_TRUE(map.getTextureTable().empty());

    int portalCount = 0;
    for (ECS::Entity* ent : scope.world->each<PortalComponent>()) {
        ++portalCount;
        EXPECT_TRUE(ent->has<AABBComponent>());
        EXPECT_FALSE(ent->has<SolidComponent>());
        EXPECT_FALSE(ent->has<TileComponent>());
        EXPECT_FALSE(ent->has<TextureComponent>());
    }
    EXPECT_EQ(portalCount, 3);

    ECS::Entity* inEntity = findPortalById(scope.world, "in");
    ASSERT_NE(inEntity, nullptr);
    auto inBox = inEntity->get<AABBComponent>();
    EXPECT_FLOAT_EQ(inBox->left(), 256.0f);
    EXPECT_FLOAT_EQ(inBox->top(), 360.0f);
    EXPECT_FLOAT_EQ(inBox->collisionBox_.width, 64.0f);
    EXPECT_FLOAT_EQ(inBox->collisionBox_.height, 24.0f);
    auto inPortal = inEntity->get<PortalComponent>();
    EXPECT_EQ(inPortal->id, "in");
    EXPECT_EQ(inPortal->targetPortalId, "out");
    EXPECT_EQ(inPortal->targetMap, "");
    EXPECT_EQ(inPortal->direction, "down");
    EXPECT_TRUE(inPortal->trigger);
    EXPECT_EQ(inPortal->exitMode, "place");
    EXPECT_EQ(inPortal->exitDirection, "up");

    ECS::Entity* outEntity = findPortalById(scope.world, "out");
    ASSERT_NE(outEntity, nullptr);
    auto outBox = outEntity->get<AABBComponent>();
    EXPECT_FLOAT_EQ(outBox->left(), 384.0f);
    EXPECT_FLOAT_EQ(outBox->top(), 360.0f);
    EXPECT_FLOAT_EQ(outBox->collisionBox_.width, 64.0f);
    EXPECT_FLOAT_EQ(outBox->collisionBox_.height, 32.0f);
    auto outPortal = outEntity->get<PortalComponent>();
    EXPECT_EQ(outPortal->id, "out");
    EXPECT_TRUE(outPortal->targetPortalId.empty());
    EXPECT_EQ(outPortal->targetMap, resolvedSibling(fixture.path(), "other.tmx"));
    EXPECT_EQ(outPortal->direction, "down");
    EXPECT_FALSE(outPortal->trigger);
    EXPECT_EQ(outPortal->exitMode, "emerge");
    EXPECT_EQ(outPortal->exitDirection, "up");

    ECS::Entity* selfEntity = findPortalById(scope.world, "self");
    ASSERT_NE(selfEntity, nullptr);
    EXPECT_EQ(selfEntity->get<PortalComponent>()->targetMap, "");

    int propertiesCount = 0;
    std::string nextMap;
    for (ECS::Entity* ent : scope.world->each<MapPropertiesComponent>()) {
        ++propertiesCount;
        nextMap = ent->get<MapPropertiesComponent>()->nextMap;
    }
    EXPECT_EQ(propertiesCount, 1);
    EXPECT_EQ(nextMap, resolvedSibling(fixture.path(), "next_world.tmx"));
}

TEST_F(GameMapTest, ParsesCameraRegionsPropertyIntoGamePixels) {
    WorldScope scope;
    TempFixture fixture("camera_regions");
    const std::string extraMapProps =
            R"XML(  <property name="camera_regions" type="string" value="0,0,10,5;2,6,8,4"/>
)XML";
    fixture.write(extraMapProps, "");

    GameMap map(fixture.path());
    map.loadMap(scope.world, false);

    ECS::Entity* propsEntity = scope.world->findFirst<MapPropertiesComponent>();
    ASSERT_NE(propsEntity, nullptr);
    auto props = propsEntity->get<MapPropertiesComponent>();
    ASSERT_EQ(props->cameraRegions.size(), 2u);
    EXPECT_FLOAT_EQ(props->cameraRegions[0].x, 0.0f);
    EXPECT_FLOAT_EQ(props->cameraRegions[0].y, 0.0f);
    EXPECT_FLOAT_EQ(props->cameraRegions[0].width, 320.0f);
    EXPECT_FLOAT_EQ(props->cameraRegions[0].height, 160.0f);
    EXPECT_FLOAT_EQ(props->cameraRegions[1].x, 64.0f);
    EXPECT_FLOAT_EQ(props->cameraRegions[1].y, 192.0f);
    EXPECT_FLOAT_EQ(props->cameraRegions[1].width, 256.0f);
    EXPECT_FLOAT_EQ(props->cameraRegions[1].height, 128.0f);
}

TEST_F(GameMapTest, TargetMapEqualsCurrentFileSelfWarp) {
    WorldScope scope;
    TempFixture fixture("self_warp");
    const std::string absoluteFixture =
            std::filesystem::absolute(fixture.path()).lexically_normal().string();
    const std::string portalXml =
            R"XML(  <object id="20" name="by_name" x="64" y="64" width="32" height="16">
   <properties>
    <property name="id" type="string" value="by_name"/>
    <property name="target_map" type="string" value=")XML" + fixture.fileName() + R"XML("/>
   </properties>
  </object>
  <object id="21" name="by_absolute" x="128" y="64" width="32" height="16">
   <properties>
    <property name="id" type="string" value="by_absolute"/>
    <property name="target_map" type="string" value=")XML" + absoluteFixture + R"XML("/>
   </properties>
  </object>
)XML";
    fixture.write("", portalXml);

    GameMap map(fixture.path());
    map.loadMap(scope.world, false);

    ECS::Entity* byName = findPortalById(scope.world, "by_name");
    ECS::Entity* byAbsolute = findPortalById(scope.world, "by_absolute");
    ASSERT_NE(byName, nullptr);
    ASSERT_NE(byAbsolute, nullptr);
    EXPECT_EQ(byName->get<PortalComponent>()->targetMap, "");
    EXPECT_EQ(byAbsolute->get<PortalComponent>()->targetMap, "");
}

TEST_F(GameMapTest, LegacyEntitiesUnchangedByHeadlessFlag) {
    WorldScope scope;
    TempFixture fixture("legacy");
    fixture.write("", "");

    GameMap map(fixture.path());
    map.loadMap(scope.world, false);

    EXPECT_TRUE(map.isMapLoaded());
    EXPECT_EQ(map.getWidth(), 20);
    EXPECT_EQ(map.getHeight(), 15);
    EXPECT_EQ(map.getPixelWidth(), 640);
    EXPECT_EQ(map.getPixelHeight(), 480);
    EXPECT_TRUE(map.getTextureTable().empty());
    ASSERT_NE(map.getBackgroundLayer(), nullptr);
    ASSERT_NE(map.getGraphicsLayer(), nullptr);
    EXPECT_EQ(map.getBackgroundLayer()[0][0], 0u);
    EXPECT_EQ(map.getGraphicsLayer()[0][0], 0u);

    int pipeCount = 0;
    ECS::Entity* pipe = nullptr;
    for (ECS::Entity* ent : scope.world->each<PipeComponent>()) {
        ++pipeCount;
        pipe = ent;
    }
    ASSERT_EQ(pipeCount, 1);
    ASSERT_NE(pipe, nullptr);
    EXPECT_TRUE(pipe->has<SolidComponent>());
    EXPECT_TRUE(pipe->has<TileComponent>());
    EXPECT_TRUE(pipe->has<AABBComponent>());

    int piranhaCount = 0;
    for (ECS::Entity* ent : scope.world->each<EnemyComponent>()) {
        if (ent->get<EnemyComponent>()->type_ == Enemy::PIRANHA_PLANT) {
            ++piranhaCount;
        }
    }
    EXPECT_EQ(piranhaCount, 1);

    ECS::Entity* questionBlock = scope.world->findFirst<QuestionBlockComponent>();
    ASSERT_NE(questionBlock, nullptr);
    EXPECT_TRUE(questionBlock->get<QuestionBlockComponent>()->coin);

    ECS::Entity* pole = scope.world->findFirst<PoleComponent>();
    ASSERT_NE(pole, nullptr);
    EXPECT_EQ(pole->get<PoleComponent>()->poleDir, Object::PoleDir::RIGHT);
    ASSERT_TRUE(pole->has<ObjectComponent>());
    EXPECT_EQ(pole->get<ObjectComponent>()->type, Object::Type::FINAL_FLAG_POLE);

    const Vector2 spawnP1 = map.getSpawnPositionP1();
    EXPECT_FLOAT_EQ(spawnP1.x, 2.0f);
    EXPECT_FLOAT_EQ(spawnP1.y, 10.0f);
    const Vector2 spawnP2 = map.getSpawnPositionP2();
    EXPECT_FLOAT_EQ(spawnP2.x, 0.0f);
    EXPECT_FLOAT_EQ(spawnP2.y, 10.0f);

    ECS::Entity* mapProperties = scope.world->findFirst<MapPropertiesComponent>();
    ASSERT_NE(mapProperties, nullptr);
    EXPECT_TRUE(mapProperties->get<MapPropertiesComponent>()->cameraRegions.empty());
}

TEST_F(GameMapTest, CastleObjectIsNonSolidWithCastleTexture) {
    WorldScope scope;
    TempFixture fixture("castle");
    const std::string castleXml =
            R"XML(  <object id="5" x="160" y="128" width="80" height="80">
   <properties>
    <property name="type" type="string" value="CASTLE"/>
   </properties>
  </object>
)XML";
    fixture.write("", "", castleXml);

    GameMap map(fixture.path());
    map.loadMap(scope.world, false);

    ECS::Entity* castle = nullptr;
    for (ECS::Entity* ent : scope.world->each<ObjectComponent>()) {
        if (ent->get<ObjectComponent>()->type == Object::Type::CASTLE) {
            castle = ent;
            break;
        }
    }
    ASSERT_NE(castle, nullptr);
    ASSERT_TRUE(castle->has<TextureComponent>());
    EXPECT_EQ(castle->get<TextureComponent>()->textureId_, TextureId::CASTLE_SMALL);
    ASSERT_TRUE(castle->has<AABBComponent>());
    auto box = castle->get<AABBComponent>();
    EXPECT_FLOAT_EQ(box->left(), 320.0f);
    EXPECT_FLOAT_EQ(box->top(), 256.0f);
    EXPECT_FLOAT_EQ(box->collisionBox_.width, 160.0f);
    EXPECT_FLOAT_EQ(box->collisionBox_.height, 160.0f);
    EXPECT_FALSE(castle->has<SolidComponent>());
    EXPECT_FALSE(castle->has<TileComponent>());
}

TEST_F(GameMapTest, MovingPlatformObjectParsesPropsIndependentOfOrder) {
    WorldScope scope;
    TempFixture fixture("moving_platform");
    const std::string liftXml =
            R"XML(  <object id="6" x="160" y="64" width="48" height="16">
   <properties>
    <property name="speed" type="float" value="1.2"/>
    <property name="range_tiles" type="int" value="4"/>
    <property name="axis" type="string" value="horizontal"/>
    <property name="type" type="string" value="MOVING_PLATFORM"/>
   </properties>
  </object>
  <object id="7" x="256" y="64" width="64" height="16">
   <properties>
    <property name="type" type="string" value="MOVING_PLATFORM"/>
   </properties>
  </object>
)XML";
    fixture.write("", "", liftXml);

    GameMap map(fixture.path());
    map.loadMap(scope.world, false);

    std::vector<ECS::Entity*> lifts;
    for (ECS::Entity* ent : scope.world->each<LiftComponent>()) {
        lifts.push_back(ent);
    }
    ASSERT_EQ(lifts.size(), 2u);

    ECS::Entity* lift3 = nullptr;
    ECS::Entity* lift4 = nullptr;
    for (ECS::Entity* ent : lifts) {
        ASSERT_TRUE(ent->has<AABBComponent>());
        const float width = ent->get<AABBComponent>()->getWidth();
        if (width == 96.0f) lift3 = ent;
        if (width == 128.0f) lift4 = ent;
    }
    ASSERT_NE(lift3, nullptr);
    ASSERT_NE(lift4, nullptr);

    {
        auto box = lift3->get<AABBComponent>();
        EXPECT_FLOAT_EQ(box->left(), 320.0f);
        EXPECT_FLOAT_EQ(box->top(), 128.0f);
        EXPECT_FLOAT_EQ(box->collisionBox_.width, 96.0f);
        EXPECT_FLOAT_EQ(box->collisionBox_.height, 32.0f);
        ASSERT_TRUE(lift3->has<TextureComponent>());
        EXPECT_EQ(lift3->get<TextureComponent>()->textureId_, TextureId::LIFT_3);
        auto lift = lift3->get<LiftComponent>();
        EXPECT_EQ(lift->axis, "horizontal");
        EXPECT_FLOAT_EQ(lift->rangePx, 128.0f);
        EXPECT_FLOAT_EQ(lift->speedPerTick, 1.2f);
        ASSERT_TRUE(lift3->has<ObjectComponent>());
        EXPECT_EQ(lift3->get<ObjectComponent>()->type, Object::Type::MOVING_PLATFORM);
        EXPECT_TRUE(lift3->has<SolidComponent>());
        EXPECT_FALSE(lift3->has<TileComponent>());
        EXPECT_FALSE(lift3->has<KineticComponent>());
        EXPECT_FALSE(lift3->has<GravityComponent>());
    }
    {
        auto box = lift4->get<AABBComponent>();
        EXPECT_FLOAT_EQ(box->collisionBox_.width, 128.0f);
        EXPECT_FLOAT_EQ(box->collisionBox_.height, 32.0f);
        ASSERT_TRUE(lift4->has<TextureComponent>());
        EXPECT_EQ(lift4->get<TextureComponent>()->textureId_, TextureId::LIFT_4);
        auto lift = lift4->get<LiftComponent>();
        EXPECT_EQ(lift->axis, "vertical");
        EXPECT_FLOAT_EQ(lift->rangePx, 96.0f);
        EXPECT_FLOAT_EQ(lift->speedPerTick, 0.8f);
        ASSERT_TRUE(lift4->has<ObjectComponent>());
        EXPECT_EQ(lift4->get<ObjectComponent>()->type, Object::Type::MOVING_PLATFORM);
        EXPECT_TRUE(lift4->has<SolidComponent>());
        EXPECT_FALSE(lift4->has<TileComponent>());
    }
}

TEST_F(GameMapTest, RepeatedLoadAndUnloadInOneProcessDoesNotCrash) {
    TempFixture fixture("repeat");
    fixture.write("", "");

    for (int i = 0; i < 5; ++i) {
        WorldScope scope;
        auto* map = new GameMap(fixture.path());
        map->loadMap(scope.world, false);
        EXPECT_TRUE(map->isMapLoaded());
        EXPECT_TRUE(map->getTextureTable().empty());
        map->unloadTextures();
        map->unloadTextures();
        delete map;
    }
}
