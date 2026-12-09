#pragma once
#include "raylib.h"
#include "globals.h"
#include <string>
using namespace std;

// gun component
struct Gun_Part {
    string Part_Name;
    float part_width;
    float part_height;
    Gun_Part* Part_Front  = NULL;
    Gun_Part* Part_Back   = NULL;
    Gun_Part* Part_Top    = NULL;
    Gun_Part* Part_Bottom[3] = {NULL, NULL, NULL}; // needed an array here cuz magizine, trigger and grip
};

// full gun passthrough
struct Gun {
    Gun_Part* Receiver = NULL;
};


// SEPERATE THESE 2 INTO 2 PARTS, ONE FOR CONNECTIONS AND THE OTHER FOR MAKING PARTS
Gun build_gun () {

    Gun_Part* receiver  = new Gun_Part{"Receiver", 160, 40};    // the base

    Gun_Part* barrel    = new Gun_Part{"Barrel", 90, 10};       // main component
    Gun_Part* magazine  = new Gun_Part{"Magazine", 45, 60};     // main component
    Gun_Part* trigger   = new Gun_Part{"Trigger", 5, 15};       // main component
    Gun_Part* grip      = new Gun_Part{"Grip", 45, 50};         // main component

    
    Gun_Part* stock     = new Gun_Part{"Stock", 120, 55};       // optional
    Gun_Part* muzzle    = new Gun_Part{"Muzzle", 30, 18};       // optional
    Gun_Part* optic     = new Gun_Part{"Optic", 80, 22};        // optional

    // need special condition, if no handguard then foregrip should not exist
    Gun_Part* handguard = new Gun_Part{"Handguard", 140, 30};   // optional
    Gun_Part* foregrip  = new Gun_Part{"Foregrip", 20, 45};     // optional


    /////////////////////////////////////////////////////////////

    receiver->Part_Back = stock;            // optional part
    receiver->Part_Front = handguard;       // optional part, if not exist then should be barrel

    barrel->Part_Front = muzzle;            // optional part
    barrel->Part_Back = handguard;          // optional part, if not exist then should be Receiver

    stock->Part_Front = receiver;           // optional part
    muzzle->Part_Back = barrel;             // optional part

    handguard->Part_Front = barrel;         // handguard sits between barrel and receiver
    handguard->Part_Back = receiver;        // handguard sits between barrel and receiver

    receiver->Part_Top = optic;             // optional part
    optic->Part_Bottom[0] = receiver;       // optional part

    receiver->Part_Bottom[0] = magazine;    // main component, front of the receiver underside
    receiver->Part_Bottom[1] = trigger;     // main component, middle of the receiver underside
    receiver->Part_Bottom[2] = grip;        // main component, rear of the receiver underside

    magazine->Part_Top = receiver;          // link back up to the receiver
    trigger->Part_Top = receiver;           // link back up to the receiver
    grip->Part_Top = receiver;              // link back up to the receiver

    handguard->Part_Bottom[0] = foregrip;   // optional part, needs the handguard to exist
    foregrip->Part_Top = handguard;         // optional part, needs the handguard to exist

    Gun gun;
    gun.Receiver = receiver;
    return gun;
}

/////////////////////////////////////////////////////////////

void Draw_Graphic (Gun_Part* Part, float Left_Edge_X, float Top_Edge_Y) {
    DrawRectangleLines(Left_Edge_X, Top_Edge_Y, Part->part_width, Part->part_height, RAYWHITE);
}

void Draw_Gun (Gun gun) {

    Gun_Part* receiver = gun.Receiver;
    Gun_Part* Current_Part = NULL;

    float Center_X  = SCREEN_WIDTH  / 2.0f;
    float Center_Y  = SCREEN_HEIGHT / 2.0f;
    float Receiver_Left_Edge_X =  Center_X - receiver->part_width;
    
    ////// draw base 
    Current_Part = receiver;
    Draw_Graphic(Current_Part, Receiver_Left_Edge_X, Center_Y - Current_Part->part_height / 2);

    float Receiver_Top_Edge_Y = Center_Y - receiver->part_height / 2;

    // top part
    if (receiver->Part_Top != NULL) {
        Draw_Graphic(receiver->Part_Top, Receiver_Left_Edge_X, Receiver_Top_Edge_Y - receiver->Part_Top->part_height);
    }

    // bottom parts, side by side
    float Receiver_Bottom_Left_Edge_X = Receiver_Left_Edge_X;
    for (int i = 0; i < 3; i++) {
        if (receiver->Part_Bottom[i] == NULL) continue;
        Draw_Graphic(receiver->Part_Bottom[i], Receiver_Bottom_Left_Edge_X, Receiver_Top_Edge_Y + receiver->part_height);
        Receiver_Bottom_Left_Edge_X += receiver->Part_Bottom[i]->part_width;
    }

    ////// draw all components to the left
    float Part_Left_Edge_X = Receiver_Left_Edge_X;
    Current_Part = receiver;                        // reset to reciever
    while (Current_Part->Part_Front != NULL) {
        Current_Part = Current_Part->Part_Front;
        Part_Left_Edge_X -= Current_Part->part_width;

        float Part_Top_Edge_Y = Center_Y - Current_Part->part_height / 2;
        Draw_Graphic(Current_Part, Part_Left_Edge_X, Part_Top_Edge_Y);

        // top parts
        if (Current_Part->Part_Top != NULL) {
            Draw_Graphic(Current_Part->Part_Top, Part_Left_Edge_X, Part_Top_Edge_Y - Current_Part->Part_Top->part_height);
        }

        // bottom parts, side by side
        float Bottom_Left_Edge_X = Part_Left_Edge_X;
        for (int i = 0; i < 3; i++) {
            if (Current_Part->Part_Bottom[i] == NULL) continue;
            Draw_Graphic(Current_Part->Part_Bottom[i], Bottom_Left_Edge_X, Part_Top_Edge_Y + Current_Part->part_height);
            Bottom_Left_Edge_X += Current_Part->Part_Bottom[i]->part_width;
        }
    }


    ////// draw all components to the RIGHT

        Part_Left_Edge_X = Receiver_Left_Edge_X + receiver->part_width;
    Current_Part = receiver;
    while (Current_Part->Part_Back != NULL) {
        Current_Part = Current_Part->Part_Back;

        float Part_Top_Edge_Y = Center_Y - Current_Part->part_height / 2;
        Draw_Graphic(Current_Part, Part_Left_Edge_X, Part_Top_Edge_Y);

        // top part
        if (Current_Part->Part_Top != NULL) {
            Draw_Graphic(Current_Part->Part_Top, Part_Left_Edge_X, Part_Top_Edge_Y - Current_Part->Part_Top->part_height);
        }

        // bottom parts, side by side
        float Bottom_Left_Edge_X = Part_Left_Edge_X;
        for (int i = 0; i < 3; i++) {
            if (Current_Part->Part_Bottom[i] == NULL) continue;
            Draw_Graphic(Current_Part->Part_Bottom[i], Bottom_Left_Edge_X, Part_Top_Edge_Y + Current_Part->part_height);
            Bottom_Left_Edge_X += Current_Part->Part_Bottom[i]->part_width;
        }

        Part_Left_Edge_X += Current_Part->part_width;
    }
}