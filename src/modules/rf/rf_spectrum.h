#ifndef __RF_SPECTRUM_H__
#define __RF_SPECTRUM_H__

void rf_spectrum();
void rf_SquareWave();
void rf_CC1101_rssi();

// Synthetic previews of the screens above (`ui preview ...`), no radio needed.
void rf_preview_spectrum();
void rf_preview_squarewave();
void rf_preview_rssi();
void rf_preview_rssi_range();

#endif
