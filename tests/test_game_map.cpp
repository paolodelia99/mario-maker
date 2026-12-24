#include <gtest/gtest.h>
#include <map>
#include <stdexcept>
#include <type_traits>

#include "ECS.h"
#include "Components.h"
#include "GameMap.h"

static_assert(!std::is_copy_constructible<GameMap>::value,
              "GameMap owns map layer memory and tile textures; it must not be copyable");
static_assert(!std::is_copy_assignable<GameMap>::value,
              "GameMap owns map layer memory and tile textures; it must not be copy-assignable");

TEST(GameMapTest, NonCopyableAndNonAssignable) {
    EXPECT_FALSE(std::is_copy_constructible<GameMap>::value);
    EXPECT_FALSE(std::is_copy_assignable<GameMap>::value);
}

TEST(GameMapTest, FreshMapWithoutLoadHasSafeDtorAndUnload) {
    GameMap g("unused-unloaded-map.tmx");
    EXPECT_FALSE(g.isMapLoaded());
    EXPECT_NO_THROW(g.unloadTextures());
    EXPECT_NO_THROW(g.unloadTextures());
}

TEST(GameMapTest, MissingTextureThrowsRuntimeError) {
    GameMap g("unused-unloaded-map.tmx");
    EXPECT_TRUE(g.getTextureTable().empty());
    EXPECT_THROW(g.getTexture(12345), std::runtime_error);
}
