//
// Created by paolo on 08/01/21.
//

#include <cmath>
#include <filesystem>
#include <iostream>
#include <sstream>
#include <Constants.h>
#include "../include/GameMap.h"
#include "../include/Log.h"

namespace {

std::string trimCopy(const std::string& text) {
    const size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return "";
    }
    const size_t last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

std::vector<Rectangle> parseCameraRegions(const std::string& raw) {
    std::vector<Rectangle> regions;
    std::stringstream entries(raw);
    std::string entry;
    while (std::getline(entries, entry, ';')) {
        entry = trimCopy(entry);
        if (entry.empty()) {
            continue;
        }
        std::stringstream fields(entry);
        std::string field;
        std::vector<int> values;
        while (std::getline(fields, field, ',')) {
            field = trimCopy(field);
            try {
                size_t consumed = 0;
                const int value = std::stoi(field, &consumed);
                if (consumed != field.size()) {
                    throw std::invalid_argument("trailing characters");
                }
                values.push_back(value);
            } catch (const std::exception&) {
                values.clear();
                break;
            }
        }
        if (values.size() != 4 || values[2] <= 0 || values[3] <= 0) {
            Log::warn("Ignoring invalid camera_regions entry: %s", entry.c_str());
            continue;
        }
        regions.push_back(Rectangle{
                static_cast<float>(values[0] * GAME_TILE_SIZE),
                static_cast<float>(values[1] * GAME_TILE_SIZE),
                static_cast<float>(values[2] * GAME_TILE_SIZE),
                static_cast<float>(values[3] * GAME_TILE_SIZE)});
    }
    return regions;
}

} // namespace

std::string resolveMapPath(const std::string& currentMapPath, const std::string& target) {
    if (target.empty()) {
        return "";
    }
    namespace fs = std::filesystem;
    fs::path base = fs::absolute(fs::path(currentMapPath)).lexically_normal().parent_path();
    fs::path targetPath(target);
    fs::path resolved = targetPath.is_absolute() ? targetPath : (base / targetPath);
    return resolved.lexically_normal().string();
}

GameMap::GameMap(std::string filename)
:name(filename)
{
    loaded_ = false;
    width_ = 0;
    height_ = 0;
    graphicsLayer_ = nullptr;
    backgroundLayer_ = nullptr;
    texturesLoaded_ = false;
    spawnPositionP1_ = {0.0f, 0.0f};
    spawnPostionP2_ = {0.0f, 0.0f};
    cameraRegions_.clear();
}

GameMap::~GameMap() {
    freeLayers();
    unloadTextures();
}

void GameMap::freeLayers() {
    if (graphicsLayer_ != nullptr) {
        for (int i = 0; i < width_; i++) {
            delete[] graphicsLayer_[i];
        }
        delete[] graphicsLayer_;
        graphicsLayer_ = nullptr;
    }
    if (backgroundLayer_ != nullptr) {
        for (int i = 0; i < width_; i++) {
            delete[] backgroundLayer_[i];
        }
        delete[] backgroundLayer_;
        backgroundLayer_ = nullptr;
    }
}

void GameMap::loadMap(ECS::World* world, bool loadTextures) {
    tmx::Map map;
    if(map.load(name))
    {
        // Get Map sizes
        loadMapBasicInfo(map.getTileCount());

        // Load properties
        loadProperties(map.getProperties());

        ECS::Entity* mapProperties = world->create();
        mapProperties->assign<MapPropertiesComponent>(
                MapPropertiesComponent{resolveMapPath(name, nextMapRaw_), cameraRegions_});

        // Load layers
        std::set<unsigned int> usedTiles = loadLayers(map.getLayers(), world);

        // Load tileset
        if (loadTextures) {
            loadMapTiles(const_cast<std::vector<tmx::Tileset> &>(map.getTilesets()), usedTiles);
        }
    } else {
        Log::error("Map load failed: %s", name.c_str());
        throw "Cannot load map from " + name;
    }

    this->loaded_ = true;
    Log::info("Map loaded: %s tiles=%dx%d pixels=%dx%d",
              name.c_str(), width_, height_, getPixelWidth(), getPixelHeight());
}

void GameMap::loadMapBasicInfo(const tmx::Vector2u &orientation) {
    freeLayers();
    width_ = orientation.x;
    height_ = orientation.y;

    graphicsLayer_ = new unsigned int*[width_];
    backgroundLayer_ = new unsigned int*[width_];
    for (int i = 0; i < width_; i++)
    {
        graphicsLayer_[i] = new unsigned int[height_]();
        backgroundLayer_[i] = new unsigned int[height_]();
    }
}

void GameMap::loadProperties(const std::vector<tmx::Property> properties) {
    Vector2 marioSpawn = {0.0f, 0.0f};
    nextMapRaw_.clear();
    cameraRegions_.clear();
    for (const tmx::Property& property : properties)
    {
        if (property.getName() == "spawn_mario_x") {
            marioSpawn.x = property.getIntValue();

        } else if (property.getName() == "spawn_mario_y") {
            marioSpawn.y = property.getIntValue();
        } else if (property.getName() == "next_map" && property.getType() == tmx::Property::Type::String) {
            nextMapRaw_ = property.getStringValue();
        } else if (property.getName() == "camera_regions" && property.getType() == tmx::Property::Type::String) {
            cameraRegions_ = parseCameraRegions(property.getStringValue());
        }
    }

    spawnPositionP1_ = marioSpawn;
    spawnPostionP2_ = Vector2{marioSpawn.x - 2, marioSpawn.y};
}

std::set<unsigned int> GameMap::loadLayers(const std::vector<tmx::Layer::Ptr>& layers, ECS::World* world) {
    std::set<unsigned int> usedTilesSet;

    for (const auto& layer : layers)
    {
        if(layer->getType() == tmx::Layer::Type::Object)
        {
            std::string layerName = layer->getName();
            if (layerName != "ground" && layerName != "pipes" && layerName != "bricks" &&
                layerName != "question_block" && layerName != "square_brick" &&
                layerName != "enemies" && layerName != "objects" && layerName != "portals") {
                Log::warn("Skipping unknown object layer: %s", layerName.c_str());
                continue;
            }
            const auto& objectLayer = layer->getLayerAs<tmx::ObjectGroup>();
            const auto& objects = objectLayer.getObjects();

            for (const auto& object : objects)
            {
                std::vector<tmx::Property> properties = object.getProperties();
                tmx::FloatRect AABB = object.getAABB();
                ECS::Entity* ent = world->create();

                loadTileEntity(ent, AABB, properties, layerName);
            }
        }
        else if(layer->getType() == tmx::Layer::Type::Tile)
        {
            unsigned int** mapToLoad = nullptr;
            if (layer->getName() == "background")
            {
                mapToLoad = backgroundLayer_;
            } else if (layer->getName() == "graphics")
            {
                mapToLoad = graphicsLayer_;
            }

            if (mapToLoad == nullptr) {
                Log::warn("Skipping unknown tile layer: %s", layer->getName().c_str());
                continue;
            }

            const auto& tileLayer = layer->getLayerAs<tmx::TileLayer>();
            const auto & tiles = tileLayer.getTiles();
            for (int j = 0; j < height_; j++)
            {
                for (int i = 0; i < width_; i++)
                {
                    unsigned int value = tiles.at(i + j * width_).ID;
                    mapToLoad[i][j] = value;
                    usedTilesSet.insert(value);
                }
            }
        }
    }

    return usedTilesSet;
}

Texture2D GameMap::getTexture(const std::string& path, tmx::Vector2u tilePosition, tmx::Vector2u tileSize) {
    Image image = LoadImage(path.c_str());
    ImageCrop(&image, (Rectangle){
        static_cast<float>(tilePosition.x - 16.f),
        static_cast<float>(tilePosition.y),
        static_cast<float>(tileSize.x),
        static_cast<float>(tileSize.y)});
    ImageResize(&image, 32, 32);

    Texture2D texture2D = LoadTextureFromImage(image);
    UnloadImage(image);

    return texture2D;
}

void GameMap::loadMapTiles(std::vector<tmx::Tileset> &tileset, const std::set<unsigned int>& usedTiles) {
    const auto& tiles = tileset.at(0).getTiles();
    for(const auto& tile : tiles)
    {
        if (usedTiles.count(tile.ID))
        {
            Texture2D texture2D = getTexture(tile.imagePath, tile.imagePosition, tile.imageSize);
            auto* pTileTexture = new TileTexture_{texture2D, static_cast<int8_t>(tile.ID)};
            mapTextureTable_.insert(std::make_pair(tile.ID, pTileTexture));
            texturesLoaded_ = true;
        }
    }
}

Texture2D GameMap::getTexture(unsigned int id)
{
    auto it = mapTextureTable_.find(id);
    if (it != mapTextureTable_.end()){
        return it->second->texture;
    } else {
        throw "Texture not found";
    }
}

void GameMap::unloadTextures()
{
    if (!texturesLoaded_) {
        return;
    }
    for (const auto &p : mapTextureTable_)
    {
        if (IsTextureValid(p.second->texture)) {
            UnloadTexture(p.second->texture);
        }
        delete p.second;
    }
    mapTextureTable_.clear();
    texturesLoaded_ = false;
}

int GameMap::getHeight() const {
    return height_;
}

int GameMap::getWidth() const {
    return width_;
}

const Vector2 &GameMap::getSpawnPositionP1() const {
    return spawnPositionP1_;
}

const Vector2 &GameMap::getSpawnPositionP2() const {
    return spawnPostionP2_;
}

unsigned int **GameMap::getGraphicsLayer() const {
    return graphicsLayer_;
}

unsigned int **GameMap::getBackgroundLayer() const {
    return backgroundLayer_;
}

const std::map<unsigned int, TileTexture> &GameMap::getTextureTable() const {
    return mapTextureTable_;
}

int GameMap::getPixelHeight() const {
    return height_ * 32;
}

int GameMap::getPixelWidth() const {
    return width_ * 32;
}

void GameMap::loadTileEntity(
        ECS::Entity* ent,
        tmx::FloatRect AABB,
        std::vector<tmx::Property> properties,
        std::string layerName) {
    if (layerName == "portals") {
        loadPortalEntity(ent, AABB, properties);
        return;
    }

    // Adjust coordinates
    float x = std::round((AABB.left * 2) / 32) * 32;
    float y = std::round((AABB.top * 2) / 32) * 32;
    float width, height;
    if (std::round(AABB.width) <= TILE_SIZE + 2) {
        width = GAME_TILE_SIZE;
    } else {
        int n = (int) std::round(AABB.width / 16);
        width = GAME_TILE_SIZE * n;
    }

    if (std::round(AABB.height) <= TILE_SIZE + 2) {
        height = GAME_TILE_SIZE;
    } else {
        int n = (int) std::round(AABB.height / 16);
        height = GAME_TILE_SIZE * n;
    }

    ECS::ComponentHandle<AABBComponent> aabb = ent->assign<AABBComponent>(Rectangle{x , y, width, height});
    ent->assign<SolidComponent>();
    ent->assign<TileComponent>();
    if (layerName == "pipes") {
        ent->assign<PipeComponent>();
        for (auto prop : properties) {
            if (prop.getName() == "has_piranha_plant" && prop.getBoolValue()) {
                ECS::World* world = ent->getWorld();
                createPiranhaPlant(world, aabb->getCenterX(), aabb->top());
            }
        }
    } else if (layerName == "bricks") ent->assign<BrickComponent>();
    else if (layerName == "ground") ent->assign<GroundComponent>();
    else if (layerName == "square_brick") ent->assign<SquareBrick>();
    else if (layerName == "question_block") {
        ent->assign<QuestionBlockComponent>();
        ent->remove<AABBComponent>();
        ent->assign<AABBComponent>(Rectangle{x, y + 0.5f, width, height});
    } else if (layerName == "enemies") {
        ent->remove<TileComponent>();
        createEnemy(ent, properties);
    } else if (layerName == "objects") {
        ent->remove<TileComponent>();
        createObject(ent, properties);
    }

    if (layerName == "bricks" || layerName == "question_block") {
        if (ent->has<BrickComponent>()) {
            ent->assign<TextureComponent>(TextureId::BRICK);
            ent->assign<BreakableComponent>();
        } else {
            ent->assign<TextureComponent>(TextureId::QUESTION_BLOCK_1);
            ent->assign<AnimationComponent>(std::vector<TextureId>{
                    TextureId::QUESTION_BLOCK_1,
                    TextureId::QUESTION_BLOCK_1,
                    TextureId::QUESTION_BLOCK_1,
                    TextureId::QUESTION_BLOCK_2,
                    TextureId::QUESTION_BLOCK_3,
                    TextureId::QUESTION_BLOCK_2,
            }, 12);
            if (!properties.empty()) {
                auto questionComponent = ent->get<QuestionBlockComponent>();
                for (const auto& property : properties) {
                    if (property.getName() == "coins" && property.getBoolValue()) {
                        questionComponent->coin = true;
                    } else if (property.getName() == "super_mario_mushroom" && property.getBoolValue()) {
                        questionComponent->superMarioMushroom = true;
                    } else if (property.getName() == "mega_mushroom" && property.getBoolValue()) {
                        questionComponent->megaMushroom = true;
                    } else if (property.getName() == "one_up_mushroom" && property.getBoolValue()) {
                        questionComponent->oneUpMushroom = true;
                    } else if (property.getName() == "flame_mushroom" && property.getBoolValue()) {
                        questionComponent->flameMushroom = true;
                    }
                }
            }
        }
        ent->assign<BounceComponent>();
    }
}

void GameMap::loadPortalEntity(
        ECS::Entity* ent,
        tmx::FloatRect AABB,
        const std::vector<tmx::Property>& properties) {
    float x = std::round(AABB.left * 2.0f);
    float y = std::round(AABB.top * 2.0f);
    float w = std::round(AABB.width * 2.0f);
    float h = std::round(AABB.height * 2.0f);
    ent->assign<AABBComponent>(Rectangle{x, y, w, h});

    PortalComponent portal;
    std::string targetMapRaw;
    for (const auto& property : properties) {
        if (property.getName() == "id") {
            portal.id = property.getStringValue();
        } else if (property.getName() == "target_portal") {
            portal.targetPortalId = property.getStringValue();
        } else if (property.getName() == "direction") {
            portal.direction = property.getStringValue();
        } else if (property.getName() == "trigger") {
            portal.trigger = property.getBoolValue();
        } else if (property.getName() == "exit_mode") {
            portal.exitMode = property.getStringValue();
        } else if (property.getName() == "exit_direction") {
            portal.exitDirection = property.getStringValue();
        } else if (property.getName() == "target_map") {
            targetMapRaw = property.getStringValue();
        }
    }

    std::string resolvedTarget = resolveMapPath(name, targetMapRaw);
    if (!resolvedTarget.empty()) {
        std::string currentAbs = std::filesystem::absolute(name).lexically_normal().string();
        if (resolvedTarget == currentAbs) {
            resolvedTarget.clear();
        }
    }
    portal.targetMap = resolvedTarget;
    ent->assign<PortalComponent>(portal);
}

Enemy::BulletType getBulletType(const std::string stringType) {
    if (stringType == "B_BULLET_BILL") return Enemy::BulletType::B_BULLET_BILL;
    else if (stringType == "R_BULLET_BILL") return Enemy::BulletType::R_BULLET_BILL;
    else if (stringType == "BLUE_BULLET_BILL") return Enemy::BulletType::BLUE_BULLET_BILL;
    else if (stringType == "GOOMBA") return Enemy::BulletType::B_GOOMBA;
    else if (stringType == "SUPER_MUSHROOM") return Enemy::BulletType::SUPER_MUSHROOM;
    else if (stringType == "ONE_UP_MUSHROOM") return Enemy::BulletType::ONE_UP_MUSHROOM;
    else return Enemy::BulletType::NO_BULLET;
}

void GameMap::createEnemy(ECS::Entity *ent, std::vector<tmx::Property> properties) {
    bool isBig = false;
    bool left = false;
    ECS::Entity* parachute = NULL;
    Enemy::BulletType bulletType = Enemy::BulletType::NO_BULLET;

    ent->assign<GravityComponent>();
    ent->assign<KineticComponent>();
    ent->assign<FrozenComponent>();

    if (!properties.empty()) {
        for (const auto& property : properties) {
            if (property.getName() == "type") {
                setEnemyType(ent, property.getStringValue());
            } else if (property.getName() == "hasParachute" && property.getBoolValue()) {
                parachute = createParachute(ent);
            } else if (property.getName() == "isBig" && property.getBoolValue()) {
                isBig = true;
            } else if (property.getName() == "left" && property.getBoolValue()) {
                left = true;
            } else if (property.getName() == "bulletType") {
                bulletType = getBulletType(property.getStringValue());
            }
        }
    }

    if (parachute) {
        ent->get<EnemyComponent>()->hasParachute = true;
        ent->remove<WalkComponent>();
        if (ent->has<KineticComponent>()) {
            ent->get<KineticComponent>()->speedX_ = 0.0f;
            ent->get<KineticComponent>()->accX_ = 0.0f;
        }
    }

    if (isBig) {
        auto aabb = ent->get<AABBComponent>();
        ent->get<EnemyComponent>()->isBig = true;
        aabb->setWidth(aabb->collisionBox_.width * 2);
        aabb->setHeight(aabb->collisionBox_.height * 2);
        if (parachute) {
            auto parAABB = parachute->get<AABBComponent>();
            parAABB->setCenterX(aabb->getCenterX());
        }
    }

    if (ent->has<ThwompComponent>() && !ent->get<ThwompComponent>()->isVertical) {
        if (!left) {
            ECS::ComponentHandle<ThwompComponent> thwompComponent = ent->get<ThwompComponent>();
            thwompComponent->setRight();
            thwompComponent->setInitialPos(ent->get<AABBComponent>()->left());
        }
    }

    auto cannonComponent = ent->get<CannonComponent>();
    if (cannonComponent) cannonComponent->setType(bulletType);
}

void GameMap::setEnemyType(ECS::Entity *ent, std::string type) {
    if (type == "GOOMBA") {
        ent->assign<EnemyComponent>(Enemy::Type::GOOMBA);
        ent->assign<WalkComponent>();
        ent->assign<TextureComponent>(TextureId::GOOMBA_1);
        ent->assign<AnimationComponent>(std::vector<TextureId>{
           TextureId::GOOMBA_1,
           TextureId::GOOMBA_2
        }, 16);
        ent->assign<UnderTileComponent>();
    } else if (type == "GOOMBRAT") {
        ent->assign<EnemyComponent>(Enemy::Type::GOOMBRAT);
        ent->assign<WalkComponent>();
        ent->assign<TextureComponent>(TextureId::GOOMBRAT_1);
        ent->assign<AnimationComponent>(std::vector<TextureId>{
            TextureId::GOOMBRAT_1,
            TextureId::GOOMBRAT_2
        }, 16);
        ent->assign<UnderTileComponent>();
    } else if (type == "KOOPA_TROOPA") {
        auto aabb = ent->get<AABBComponent>();
        ent->assign<EnemyComponent>(Enemy::Type::KOOPA_TROOPA);
        ent->assign<WalkComponent>();
        aabb->setTop(aabb->top() - 16);
        aabb->setHeight(48);
        ent->assign<TextureComponent>(TextureId::GREEN_TURTLE_1);
        ent->assign<AnimationComponent>(std::vector<TextureId>{
                TextureId::GREEN_TURTLE_1,
                TextureId::GREEN_TURTLE_2
        }, 16);
        ent->assign<UnderTileComponent>();
    } else if (type == "RED_KOOPA_TROOPA") {
        ent->assign<EnemyComponent>(Enemy::Type::RED_KOOPA_TROOPA);
        ent->assign<UnderTileComponent>();
    } else if (type == "TARTOSSO") {
        auto aabb = ent->get<AABBComponent>();
        ent->assign<EnemyComponent>(Enemy::Type::TARTOSSO);
        ent->assign<WalkComponent>();
        aabb->setTop(aabb->top() - 16);
        aabb->setHeight(48);
        ent->assign<TartossoComponent>();
        ent->assign<TextureComponent>(TextureId::TARTOSSO_1);
        ent->assign<AnimationComponent>(std::vector<TextureId>{
                TextureId::TARTOSSO_1,
                TextureId::TARTOSSO_2
        }, 16);
        ent->assign<UnderTileComponent>();
    } else if (type == "THWOMP_V") {
        auto aabb = ent->get<AABBComponent>();
        ent->assign<EnemyComponent>(Enemy::THWOMP_V);
        ent->assign<SolidComponent>();
        ent->assign<TextureComponent>(TextureId::THWOMP_2_V);
        ent->remove<GravityComponent>();
        aabb->setHeight(GAME_TILE_SIZE * 2);
        aabb->setWidth(24 * 2);
        ent->assign<ThwompComponent>();
        ent->get<ThwompComponent>()->setInitialPos(aabb->top());
        ent->assign<UnderTileComponent>();
    } else if (type == "THWOMP_H") {
        auto aabb = ent->get<AABBComponent>();
        ent->assign<EnemyComponent>(Enemy::THWOMP_H);
        ent->assign<SolidComponent>();
        ent->assign<TextureComponent>(TextureId::THWOMP_H);
        ent->remove<GravityComponent>();
        aabb->setTop(aabb->top() - 1);
        aabb->setHeight(GAME_TILE_SIZE * 2);
        aabb->setWidth(24 * 2);
        ECS::ComponentHandle<ThwompComponent> thwompComponent = ent->assign<ThwompComponent>();
        thwompComponent->setInitialPos(aabb->right());
        thwompComponent->setHorizontal();
        ent->assign<UnderTileComponent>();
    } else if (type == "BLACK_CANNON") {
        auto aabb = ent->get<AABBComponent>();
        ent->assign<TileComponent>();
        ent->assign<TextureComponent>(TextureId::BLACK_CANNON);
        aabb->setTop(aabb->top() - GAME_TILE_SIZE);
        aabb->setHeight(GAME_TILE_SIZE * 2);
        aabb->setWidth(GAME_TILE_SIZE);
        ent->assign<CannonComponent>();
    }
}

void GameMap::createPiranhaPlant(ECS::World* world, float spawnX, float spawnY) {
    auto piranhaPlant = world->create();
    float  height = GAME_TILE_SIZE + GAME_TILE_SIZE / 2;
    piranhaPlant->assign<FrozenComponent>();
    piranhaPlant->assign<EnemyComponent>(Enemy::PIRANHA_PLANT);
    piranhaPlant->assign<AABBComponent>(Rectangle{spawnX - GAME_TILE_SIZE / 2, spawnY + height , GAME_TILE_SIZE, height});
    piranhaPlant->assign<SolidComponent>();
    piranhaPlant->assign<KineticComponent>();
    piranhaPlant->assign<TextureComponent>(TextureId::PIRANHA_PLANT_1);
    piranhaPlant->assign<VerticalGrowComponent>(384);
    piranhaPlant->assign<AnimationComponent>(std::vector<TextureId>{
        TextureId::PIRANHA_PLANT_1,
        TextureId::PIRANHA_PLANT_2
    }, 12);
    piranhaPlant->assign<UnderTileComponent>();
}

void GameMap::createObject(ECS::Entity *entity, std::vector<tmx::Property> properties) {
    std::string objectType;
    for (const auto& property : properties) {
        if (property.getName() == "type") {
            objectType = property.getStringValue();
            break;
        }
    }

    if (objectType == "MOVING_PLATFORM") {
        auto aabb = entity->get<AABBComponent>();
        entity->assign<ObjectComponent>(Object::Type::MOVING_PLATFORM);
        entity->assign<TextureComponent>(
                aabb->getWidth() <= 96.0f ? TextureId::LIFT_3 : TextureId::LIFT_4);
        LiftComponent lift;
        lift.rangePx = 3.0f * static_cast<float>(GAME_TILE_SIZE);
        for (const auto& property : properties) {
            if (property.getName() == "axis") {
                lift.axis = property.getStringValue();
            } else if (property.getName() == "range_tiles") {
                lift.rangePx = static_cast<float>(property.getIntValue()) * GAME_TILE_SIZE;
            } else if (property.getName() == "speed") {
                lift.speedPerTick = property.getFloatValue();
            }
        }
        entity->assign<LiftComponent>(lift);
        return;
    }

    if (!properties.empty()) {
        for (const auto& property : properties) {
            if (property.getName() == "type") {
                if (property.getStringValue() == "FINAL_FLAG_POLE") {
                    ECS::World* world = entity->getWorld();
                    int poleHeigth = 152 * 2;
                    entity->assign<ObjectComponent>(Object::Type::FINAL_FLAG_POLE);
                    entity->assign<TextureComponent>(TextureId::FINAL_FLAG_POLE);
                    auto aabb = entity->get<AABBComponent>();
                    aabb->setLeft(aabb->left() + 8);
                    aabb->setWidth(GAME_TILE_SIZE / 2);
                    aabb->setTop(aabb->bottom() - poleHeigth);
                    aabb->setHeight(poleHeigth);

                    auto flag = world->create();
                    flag->assign<TextureComponent>(TextureId::FINAL_FLAG);
                    flag->assign<ObjectComponent>(Object::Type::FINAL_FLAG);
                    flag->assign<AABBComponent>(Rectangle{
                        aabb->left() - GAME_TILE_SIZE + 8,
                        aabb->top() + GAME_TILE_SIZE / 2,
                       GAME_TILE_SIZE,
                       GAME_TILE_SIZE
                    });
                    flag->assign<WinnerFlagComponent>();
                } else if (property.getStringValue() == "COIN") {
                    entity->assign<ObjectComponent>(Object::Type::COIN);
                    entity->assign<TextureComponent>(TextureId::COIN_1);
                    entity->assign<AnimationComponent>(std::vector<TextureId>{
                            TextureId::COIN_1,
                            TextureId::COIN_2,
                            TextureId::COIN_3,
                            TextureId::COIN_4,
                            TextureId::COIN_5,
                            TextureId::COIN_6,
                            TextureId::COIN_7,
                            TextureId::COIN_8,
                    }, 6);
                } else if (property.getStringValue() == "COIN_10") {
                    entity->assign<ObjectComponent>(Object::Type::COIN_10);
                    entity->assign<TextureComponent>(TextureId::COIN_10_1);
                    entity->assign<AnimationComponent>(std::vector<TextureId>{
                        TextureId::COIN_10_1,
                        TextureId::COIN_10_2,
                        TextureId::COIN_10_3,
                        TextureId::COIN_10_4,
                        TextureId::COIN_10_5,
                        TextureId::COIN_10_6,
                        TextureId::COIN_10_7,
                        TextureId::COIN_10_8,
                    }, 8);
                } else if (property.getStringValue() == "COIN_30") {
                    entity->assign<ObjectComponent>(Object::Type::COIN_30);
                    entity->assign<TextureComponent>(TextureId::COIN_30_1);
                    entity->assign<AnimationComponent>(std::vector<TextureId>{
                            TextureId::COIN_30_1,
                            TextureId::COIN_30_2,
                            TextureId::COIN_30_3,
                            TextureId::COIN_30_4,
                            TextureId::COIN_30_5,
                            TextureId::COIN_30_6,
                            TextureId::COIN_30_7,
                            TextureId::COIN_30_8,
                    }, 12);
                } else if (property.getStringValue() == "COIN_50") {
                    entity->assign<ObjectComponent>(Object::Type::COIN_50);
                    entity->assign<TextureComponent>(TextureId::COIN_50_1);
                    entity->assign<AnimationComponent>(std::vector<TextureId>{
                            TextureId::COIN_50_1,
                            TextureId::COIN_50_2,
                            TextureId::COIN_50_3,
                            TextureId::COIN_50_4,
                            TextureId::COIN_50_5,
                            TextureId::COIN_50_6,
                            TextureId::COIN_50_7,
                            TextureId::COIN_50_8,
                    }, 12);
                } else if (property.getStringValue() == "CASTLE") {
                    entity->remove<SolidComponent>();
                    entity->assign<ObjectComponent>(Object::Type::CASTLE);
                    entity->assign<TextureComponent>(TextureId::CASTLE_SMALL);
                }
            } else if (property.getName() == "left") {
                if (property.getBoolValue()) entity->assign<PoleComponent>(Object::PoleDir::LEFT);
                else entity->assign<PoleComponent>(Object::PoleDir::RIGHT);
            }
        }
    }
}

ECS::Entity * GameMap::createParachute(ECS::Entity *entity) {
    ECS::World* world = entity->getWorld();
    ECS::Entity* parachute = world->create();
    auto aabb = entity->get<AABBComponent>();
    parachute->assign<ObjectComponent>(Object::Type::PARACHUTE);
    parachute->assign<ParachuteComponent>(entity);
    parachute->assign<AABBComponent>(Rectangle{
            aabb->getCenterX() - static_cast<float>(GAME_TILE_SIZE / 2),
            aabb->top() + GAME_TILE_SIZE,
            GAME_TILE_SIZE,
            GAME_TILE_SIZE
    });
    parachute->assign<TextureComponent>(TextureId::PARACHUTE);
    return parachute;
}
