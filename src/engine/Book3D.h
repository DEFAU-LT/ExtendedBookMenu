#pragma once

// The book model on the Book Menu (its bookModel): shown smaller and lower, turned with a right-button
// drag, closed / opened with a key; on the New book tab it closes and other books' models slide in.
// UI / main thread unless marked.
namespace engine::Book3D
{
    void OnOpened();  // a book opened: remember its pose
    void OnClosed();  // gone: drop everything
    void Tick(float a_seconds);

    void BeginRotate();                  // ANY THREAD (input): right button down on the book
    void EndRotate();                    // ANY THREAD
    void RotateBy(float a_dx, float a_dy);  // ANY THREAD: mouse movement in pixels
    [[nodiscard]] bool Rotating();       // ANY THREAD
    void ResetRotation();

    // the extended menu shown / hidden: the book eases to its place for the menu (fBookScale /
    // fBookOffset) / back to the game's own place. ANY THREAD
    void SetMenuShown(bool a_shown);

    void ToggleClosed();  // the close key: the book closes / opens (the game's Close / Open animation)

    // New book tab: the book closes where it is ("Close" to the menu's animation graph); picking a
    // look slides what is shown off and a_look's model (closed) in; leaving brings the book back, open
    void EnterLooks();
    void ShowLook(int a_look, int a_direction);  // the shown one slides out, a_look in (-1 left, 1 right)
    void LeaveLooks();
}
