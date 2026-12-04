#pragma once
#include <string>

// Who is logged in to Geometry Dash right now.
// The mod only reads the name and ID that the game already shows.
// It never asks for, reads or stores a password.
struct Account {
    int id = 0;
    std::string name;
    bool loggedIn() const { return id > 0 && !name.empty(); }
};

Account currentAccount();
