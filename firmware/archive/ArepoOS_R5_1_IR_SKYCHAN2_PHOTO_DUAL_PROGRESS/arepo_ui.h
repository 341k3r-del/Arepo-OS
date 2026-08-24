#pragma once

namespace arepo::ui
{

void begin();
void update();

// Used by the blocking WebServer multipart callback, in throttled steps.
void draw_photo_upload_progress();

} // namespace arepo::ui
