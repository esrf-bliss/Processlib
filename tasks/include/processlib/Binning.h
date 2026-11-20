//###########################################################################
// This file is part of ProcessLib, a submodule of LImA project the
// Library for Image Acquisition
//
// Copyright (C) : 2009-2011
// European Synchrotron Radiation Facility
// BP 220, Grenoble 38043
// FRANCE
//
// This is free software; you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation; either version 3 of the License, or
// (at your option) any later version.
//
// This software is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program; if not, see <http://www.gnu.org/licenses/>.
//###########################################################################
#ifndef PROCESSLIB_BINNING_H
#define PROCESSLIB_BINNING_H
#include "processlib/LinkTask.h"
#include <vector>
namespace Tasks
{
  /** @brief Software binning of 2D images.
   *
   *  Operations:
   *  - SUM:  n x m box sum (saturates at the type maximum)
   *  - MEAN: n x m box average (a.k.a. binmean)
   *  - ANTIALIAS: separable anti-aliasing low-pass filter followed by a
   *    decimation (every n-th pixel is kept). The 1D filter is a
   *    Kaiser-windowed sinc (same design as scipy.signal.firwin).
   *  - MEAN_ANTIALIAS: same as ANTIALIAS with the 1D kernel being the
   *    convolution of the box (mean) kernel with the anti-aliasing kernel.
   *
   *  For ANTIALIAS and MEAN_ANTIALIAS, the anti-aliasing kernel is either:
   *  - a user kernel set with setFilterKernel() (used on both axes), or
   *  - designed from mFilterNumTaps, mFilterCutoff and mFilterBeta.
   *    Defaults are provided for binning factors 2 and 3:
   *      factor 2: numtaps = 65, cutoff = 7/32
   *      factor 3: numtaps = 97, cutoff = 7/48
   *      beta = 6.20426
   *    For other factors, mFilterNumTaps and mFilterCutoff are mandatory.
   *
   *  The kernel is normalized (unity DC gain) so the output has the same
   *  type and scale as the input (like MEAN). Integer outputs are rounded
   *  and clamped to the type range. Image borders are handled by mirror
   *  reflection (d c b a | a b c d | d c b a). The decimated sample of bin k
   *  is aligned with the center of the corresponding box bin; with an odd
   *  number of taps and an even binning factor the result is shifted by
   *  half a (unbinned) pixel.
   */
  class DLL_EXPORT Binning : public LinkTask
  {
  public:
    enum Operation {SUM,MEAN,ANTIALIAS,MEAN_ANTIALIAS};

    Binning();
    Binning(const Binning&);

    virtual Data process(Data&);

    /// Set a custom 1D anti-aliasing kernel (overrides the filter design
    /// parameters). An empty kernel restores the filter design.
    void setFilterKernel(const std::vector<double>&);
    const std::vector<double>& getFilterKernel() const {return mFilterKernel;}

    /// Return the effective 1D kernel applied along an axis binned by factor
    std::vector<double> getEffectiveKernel(int factor) const;

    /// Windowed-sinc low-pass FIR design, equivalent to
    /// scipy.signal.firwin(numtaps, cutoff, window=("kaiser", beta), fs=1.0, scale=True)
    static std::vector<double> firwin(int numtaps, double cutoff, double beta);

    int mXFactor;
    int mYFactor;
    Operation mOperation;

    // Anti-aliasing filter design parameters (<= 0 means default)
    int mFilterNumTaps;
    double mFilterCutoff;   ///< cycles per unbinned pixel, in ]0, 0.5[
    double mFilterBeta;     ///< Kaiser window beta (< 0 means default)

  private:
    std::vector<double> mFilterKernel;
  };
}
#endif
