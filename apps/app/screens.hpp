#pragma once

namespace ff {

// What is on screen: the welcome screen or the warehouse, and whether the help card lies over it.
// Only that, and no drawing, so it can be tested without a window. The settings, the run and the
// painted map are not in here: going to the welcome screen and back leaves them as they were.
class Screens {
public:
    bool onWelcome() const { return welcome_; }
    bool helpOpen() const { return help_; }

    void openWarehouse() { welcome_ = false; }
    void goToWelcome() {
        welcome_ = true;
        help_ = false;
    }
    void openHelp() { help_ = !welcome_; }  // the welcome screen has no help button
    // Returns whether there was a card to close, so that Escape does one thing at a time.
    bool closeHelp() {
        const bool wasOpen = help_;
        help_ = false;
        return wasOpen;
    }

    // The run stands still on the welcome screen. That is not the Pause button: whether you had
    // paused it yourself stays in the settings, and counts again when you come back.
    bool runGoesOn() const { return !welcome_; }
    // The page and the top bar don't get the mouse while the card is open. Closing it with a click
    // must not also press what is under it.
    bool pageHasMouse() const { return !help_; }

private:
    bool welcome_ = true;
    bool help_ = false;
};

}  // namespace ff
