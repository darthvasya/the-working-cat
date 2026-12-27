#pragma once

// Starting the cat when the user signs in: a value in the user's own Run key.
bool StartsAtLogin();
bool SetStartsAtLogin(bool on); // false if the registry refused
