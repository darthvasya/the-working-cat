#pragma once

// Whether the user is watching a video right now: some program keeps the screen
// awake, as players and browsers do while a video plays, and the window in front
// is the one that plays it (or fills the whole screen).
bool IsWatchingVideo();
