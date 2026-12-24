//
// Created by paolo on 06/01/21.
//

#include "../include/Menu.h"
#include "../include/Log.h"

namespace {
Font LoadSuperMarioFont(int fontSize, const char* path) {
    int codepoints[90];
    int n = 0;
    for (int c = 32; c <= 126; ++c) {
        if (c == 38 || c == 96 || c == 123 || c == 125 || c == 126) continue;
        codepoints[n++] = c;
    }
    return LoadFontEx(path, fontSize, codepoints, n);
}
}

Menu::Menu(const char* mapFilepath, int width, int height)
: mapFilepath_(mapFilepath), width(width), height(height)
{
    InitWindow(width, height, "Mario Maker");
    SetExitKey(KEY_NULL);

    InitAudioDevice();

    SetTargetFPS(60);

    Log::info("Menu initialized: window=%dx%d audioDevice=%s",
              width, height, IsAudioDeviceReady() ? "ready" : "unavailable");
}

Menu::~Menu() {

}

void Menu::menuLoop() const {
    const char* menuItems[] = {"Play Game", "Options", "Build Map"};
    Vector2 menuItemsPositions[] = {
            (Vector2){200.f, 200.0f},
            (Vector2){200.f, 260.0f},
            (Vector2){200.f, 320.0f}
    };
    Font titleFont = LoadSuperMarioFont(40, FONT_FILE_NAME);
    Font textFont = LoadSuperMarioFont(32, FONT_FILE_NAME);
    Image coin = LoadImage("../assets/imgs/Gold Coin.png");
    ImageResize(&coin, 35, 35);
    Texture2D coinTexture = LoadTextureFromImage(coin);
    int c = 0;

    UnloadImage(coin);   // Once image has been converted to texture and uploaded to VRAM, it can be unloaded from RAM
    SetTargetFPS(60);

    bool running = true;
    bool justReturnedFromGame = false;
    while (running && !WindowShouldClose())
    {
        if (!justReturnedFromGame && IsKeyPressed(KEY_ESCAPE)) {
            running = false;
            break;
        }
        justReturnedFromGame = false;

        if (IsKeyReleased(KEY_UP)) c = c - 1 >= 0 ? (c - 1) % 3 : 2;
        if (IsKeyReleased(KEY_DOWN)) c = (c + 1) % 3;
        if (IsKeyReleased(KEY_ENTER)) {
            switch (c) {
                case 0:
                    startGame();
                    justReturnedFromGame = true;
                    break;
                case 1:
                    break;
                case 2:
                    break;
            }
        };

        BeginDrawing();

        ClearBackground({0, 0, 0});

        DrawTextEx(titleFont, "Mario Maker", (Vector2){200.f, 100.0f}, titleFont.baseSize, 2, RED);
        for (int i = 0; i < 3; i++) {
            DrawTextEx(textFont, menuItems[i], menuItemsPositions[i], titleFont.baseSize, 2, WHITE);
        }

        DrawTexture(coinTexture, 150.0f, menuItemsPositions[c].y, WHITE);

        EndDrawing();
    }

    UnloadFont(titleFont);
    UnloadFont(textFont);

    CloseAudioDevice();

    CloseWindow();

    Log::info("Menu loop exited");
}

void Menu::startGame() const {
    Log::info("Starting game: map=%s", mapFilepath_ ? mapFilepath_ : "<none>");
    Game game(mapFilepath_, width, height, SECOND_PLAYER);

    game.mainLoop();

    Log::info("Returned from game loop");
}
