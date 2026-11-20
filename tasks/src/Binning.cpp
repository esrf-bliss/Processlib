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
#ifndef __unix
#define NOMINMAX
#endif
#include "processlib/ProcessExceptions.h"
#include "processlib/Binning.h"
#include "processlib/Stat.h"
#include <sstream>
#include <limits>
#include <vector>
#include <cmath>
#include <cstring>
#include <algorithm>
#include <type_traits>
using namespace Tasks;

//static function
template<class INPUT> static INPUT max_value(const INPUT &)
{
  return std::numeric_limits<INPUT>::max();
}

/** @brief generique binning but not optimized at all
 */
template<class INPUT>
inline void _default_binning(Data &aSrcData,Data &aDstData,
           int xFactor,int yFactor)
{
  INPUT *aSrcPt = (INPUT*)aSrcData.data();
  INPUT *aDstPt = (INPUT*)aDstData.data();
  INPUT MAX_VALUE = max_value(*aSrcPt);
  
  int maxLine = aSrcData.dimensions[1] / yFactor * yFactor;
  int maxColumn = aSrcData.dimensions[0] / xFactor * xFactor;

  for(int lineId = 0;lineId < maxLine;++lineId)
    {
      INPUT *aLineSrcPt = aSrcPt + aSrcData.dimensions[0] * lineId;
      INPUT *aLineDstPt = aDstPt + aDstData.dimensions[0] * (lineId / yFactor);
      for(int columnId = 0;columnId < maxColumn;++columnId)
      {
        unsigned long long result = aLineDstPt[columnId / xFactor];
        result += aLineSrcPt[columnId];
        if(result > MAX_VALUE)
          aLineDstPt[columnId / xFactor] = MAX_VALUE;
        else
          aLineDstPt[columnId / xFactor] = (INPUT) result;
      }
    }
}

/** @brief binning 2 x 2
 */
template<class INPUT>
static void _binning2x2(Data &aSrcData,Data &aDstData,int Factor)
{
  INPUT *aSrcFirstLinePt = (INPUT*)aSrcData.data();
  INPUT *aSrcSecondLinePt = aSrcFirstLinePt + aSrcData.dimensions[0];
  INPUT *aDstPt = (INPUT*)aDstData.data();
  INPUT MAX_VALUE = max_value(*aDstPt);
  for(int lineId = 0;lineId < aSrcData.dimensions[1];lineId += 2)
    {
      for(int columnId = 0;columnId < aSrcData.dimensions[0];columnId += 2,
      ++aDstPt,aSrcFirstLinePt += 2,aSrcSecondLinePt += 2)
      {
        // avoid overflow by promoting to ULL before add
        unsigned long long result = *aSrcFirstLinePt;
        result += *(aSrcFirstLinePt + 1);
        result += *aSrcSecondLinePt;
        result += *(aSrcSecondLinePt + 1);
        if(result > MAX_VALUE)
          *aDstPt = MAX_VALUE;
        else
          *aDstPt = INPUT(result);
      }
      aSrcFirstLinePt = aSrcSecondLinePt;
      aSrcSecondLinePt = aSrcFirstLinePt + aSrcData.dimensions[0];
    }
  aDstData.dimensions[0] >>= 1;
  aDstData.dimensions[1] >>= 1;
  if(Factor > 2)
    _binning2x2<INPUT>(aDstData,aDstData,Factor >> 1);
}

/**
 * Process a binning with a vertical scan line.
 *
 * The reduction method is mean.
 *
 * Only the full bins are processed. the destination pixels
 * are only set for the full bins, others are undefined.
 */
 template<class INPUT, class LINE>
 inline void _mean_binning(Data &aSrcData,Data &aDstData,
           int xFactor,int yFactor)
{
  INPUT *aSrcPt = (INPUT*)aSrcData.data();
  INPUT *aDstPt = (INPUT*)aDstData.data();

  int binLine = aSrcData.dimensions[1] / yFactor;
  int binColumn = aSrcData.dimensions[0] / xFactor;
  int binSize = xFactor * yFactor;

  std::vector<LINE> aScanLine(binColumn);

  // For each vertical bins
  for(int j1 = 0; j1 < binLine; j1++) {
    // Initialize the scan line
    std::fill(aScanLine.begin(), aScanLine.end(), 0);

    // Compute accumulation in scan line
    int j2;
    for (j2 = 0; j2 < yFactor; j2++)
      for (int i1 = 0; i1 < binColumn; i1++)
        for (int i2 = 0; i2 < xFactor; i2++)
          aScanLine[i1] += aSrcPt[aSrcData.dimensions[0] * (j1 * yFactor + j2) + i1 * xFactor + i2];

    // Copy to destination
    for (int i1 = 0; i1 < binColumn; i1++)
      // Mean accumulated bin result
      aDstPt[i1] = aScanLine[i1] / binSize;

    aDstPt += binColumn;
  }
}

/*****************************************************************************
 *  Anti-aliasing binning: separable FIR low-pass filter + decimation
 *****************************************************************************/

static const double DEFAULT_KAISER_BETA = 6.20426;

/** @brief Modified Bessel function of the first kind, order 0 (power series)
 */
static double _bessel_i0(double x)
{
  double sum = 1.;
  double term = 1.;
  double y = x * x / 4.;
  for(int k = 1;k < 500;++k)
    {
      term *= y / (double(k) * double(k));
      sum += term;
      if(term < sum * 1e-17)
        break;
    }
  return sum;
}

/** @brief Index mirror reflection, scipy.ndimage 'reflect' mode (d c b a | a b c d | d c b a)
 */
static inline int _reflect(int i,int n)
{
  if(i >= 0 && i < n)
    return i;
  if(n == 1)
    return 0;
  int period = 2 * n;
  i %= period;
  if(i < 0)
    i += period;
  return i < n ? i : period - 1 - i;
}

/** @brief floor(a / 2) for any sign of a
 */
static inline int _floor_half(int a)
{
  return a >= 0 ? a / 2 : -((-a + 1) / 2);
}

template<class OUTPUT,class ACC>
static inline OUTPUT _convert(ACC value,std::true_type /*is_integer*/)
{
  ACC v = std::floor(value + ACC(0.5));
  if(v <= ACC(std::numeric_limits<OUTPUT>::min()))
    return std::numeric_limits<OUTPUT>::min();
  if(v >= ACC(std::numeric_limits<OUTPUT>::max()))
    return std::numeric_limits<OUTPUT>::max();
  return OUTPUT(v);
}

template<class OUTPUT,class ACC>
static inline OUTPUT _convert(ACC value,std::false_type /*is_integer*/)
{
  return OUTPUT(value);
}

/** @brief Separable FIR filtering evaluated only at the decimated positions.
 *
 *  Output pixel (i,j) is the filtered value whose kernel window starts at
 *  source pixel (i * xFactor + x0, j * yFactor + y0), with
 *  x0 = floor((xFactor - Lx) / 2) so that the kernel center matches the
 *  center of the box bin.
 *
 *  Cost per output pixel: ~ Ly * xFactor + Lx multiply-adds.
 */
template<class INPUT,class ACC>
static void _antialias_binning(const Data &aSrcData,Data &aDstData,
                               int xFactor,int yFactor,
                               const std::vector<double> &aXKernel,
                               const std::vector<double> &aYKernel)
{
  const INPUT *aSrcPt = (const INPUT*)aSrcData.data();
  INPUT *aDstPt = (INPUT*)aDstData.data();

  const int width = aSrcData.dimensions[0];
  const int height = aSrcData.dimensions[1];
  const int binWidth = aDstData.dimensions[0];
  const int binHeight = aDstData.dimensions[1];

  const std::vector<ACC> kx(aXKernel.begin(),aXKernel.end());
  const std::vector<ACC> ky(aYKernel.begin(),aYKernel.end());
  const int Lx = int(kx.size());
  const int Ly = int(ky.size());
  const int x0 = _floor_half(xFactor - Lx);
  const int y0 = _floor_half(yFactor - Ly);

  // One vertically filtered source line (at the decimated row position)
  std::vector<ACC> aLine(width);

  for(int j = 0;j < binHeight;++j)
    {
      // Vertical pass: filter whole source line at decimated row position
      std::fill(aLine.begin(),aLine.end(),ACC(0));
      const int ys = j * yFactor + y0;
      for(int k = 0;k < Ly;++k)
        {
          const ACC c = ky[k];
          const INPUT *aSrcLinePt = aSrcPt + size_t(_reflect(ys + k,height)) * width;
          ACC *aLinePt = aLine.data();
          for(int x = 0;x < width;++x)
            aLinePt[x] += c * ACC(aSrcLinePt[x]);
        }

      // Horizontal pass: filter at decimated column positions only
      INPUT *aDstLinePt = aDstPt + size_t(j) * binWidth;
      for(int i = 0;i < binWidth;++i)
        {
          const int xs = i * xFactor + x0;
          ACC acc = ACC(0);
          if(xs >= 0 && xs + Lx <= width)
            {
              const ACC *aWin = aLine.data() + xs;
              for(int k = 0;k < Lx;++k)
                acc += kx[k] * aWin[k];
            }
          else
            {
              for(int k = 0;k < Lx;++k)
                acc += kx[k] * aLine[_reflect(xs + k,width)];
            }
          aDstLinePt[i] = _convert<INPUT,ACC>(acc,std::integral_constant<bool,std::numeric_limits<INPUT>::is_integer>());
        }
    }
}

static std::vector<double> _convolve(const std::vector<double> &a,const std::vector<double> &b)
{
  std::vector<double> result(a.size() + b.size() - 1,0.);
  for(size_t i = 0;i < a.size();++i)
    for(size_t j = 0;j < b.size();++j)
      result[i + j] += a[i] * b[j];
  return result;
}

std::vector<double> Binning::firwin(int numtaps,double cutoff,double beta)
{
  if(numtaps < 1)
    throw ProcessException("Binning : filter number of taps must be >= 1");
  if(!(cutoff > 0. && cutoff < 0.5))
    throw ProcessException("Binning : filter cutoff must be in ]0, 0.5[ (fs = 1)");
  if(beta < 0.)
    throw ProcessException("Binning : filter Kaiser beta must be >= 0");

  // Same algorithm as scipy.signal.firwin (lowpass, pass_zero=True, scale=True)
  const double pi = 3.14159265358979323846;
  const double c = 2. * cutoff; // relative to Nyquist
  const double alpha = 0.5 * (numtaps - 1);
  const double i0beta = _bessel_i0(beta);
  std::vector<double> h(numtaps);
  double sum = 0.;
  for(int n = 0;n < numtaps;++n)
    {
      double m = n - alpha;
      double x = pi * c * m;
      double sinc = (x == 0.) ? 1. : std::sin(x) / x;
      double w = 1.;
      if(numtaps > 1)
        {
          double r = m / alpha;
          w = _bessel_i0(beta * std::sqrt(std::max(0.,1. - r * r))) / i0beta;
        }
      h[n] = c * sinc * w;
      sum += h[n];
    }
  for(int n = 0;n < numtaps;++n)
    h[n] /= sum;
  return h;
}

void Binning::setFilterKernel(const std::vector<double> &aKernel)
{
  if(!aKernel.empty())
    {
      double sum = 0.;
      for(size_t i = 0;i < aKernel.size();++i)
        sum += aKernel[i];
      if(sum == 0.)
        throw ProcessException("Binning : filter kernel sum must not be zero");
    }
  mFilterKernel = aKernel;
}

std::vector<double> Binning::getEffectiveKernel(int factor) const
{
  if(factor <= 0)
    throw ProcessException("Binning : Factor as not been set");

  std::vector<double> aBox(factor,1. / factor);
  if(mOperation == SUM || mOperation == MEAN)
    {
      if(mOperation == SUM)
        std::fill(aBox.begin(),aBox.end(),1.);
      return aBox;
    }

  // No binning along this axis => no filtering
  if(factor == 1)
    return std::vector<double>(1,1.);

  std::vector<double> aKernel;
  if(!mFilterKernel.empty())
    {
      // Normalize to unity DC gain
      double sum = 0.;
      for(size_t i = 0;i < mFilterKernel.size();++i)
        sum += mFilterKernel[i];
      aKernel.resize(mFilterKernel.size());
      for(size_t i = 0;i < mFilterKernel.size();++i)
        aKernel[i] = mFilterKernel[i] / sum;
    }
  else
    {
      int numtaps = mFilterNumTaps;
      double cutoff = mFilterCutoff;
      double beta = mFilterBeta < 0. ? DEFAULT_KAISER_BETA : mFilterBeta;
      if(factor == 2 || factor == 3)
        {
          if(numtaps <= 0)
            numtaps = 32 * factor + 1;         // 65 / 97
          if(cutoff <= 0.)
            cutoff = 7. / (16. * factor);      // 7/32 / 7/48
        }
      else if(numtaps <= 0 || cutoff <= 0.)
        {
          std::stringstream msg;
          msg << "Binning : no default anti-aliasing filter for factor " << factor
              << ", filter number of taps and cutoff (or a kernel) must be set";
          throw ProcessException(msg.str().c_str());
        }
      aKernel = firwin(numtaps,cutoff,beta);
    }

  if(mOperation == MEAN_ANTIALIAS)
    aKernel = _convolve(aBox,aKernel);
  return aKernel;
}

Binning::Binning() :
  mXFactor(-1),mYFactor(-1),mOperation(SUM),
  mFilterNumTaps(-1),mFilterCutoff(-1.),mFilterBeta(-1.) {};
Binning::Binning(const Binning &anOther) :
  LinkTask(anOther),
  mXFactor(anOther.mXFactor),
  mYFactor(anOther.mYFactor),
  mOperation(anOther.mOperation),
  mFilterNumTaps(anOther.mFilterNumTaps),
  mFilterCutoff(anOther.mFilterCutoff),
  mFilterBeta(anOther.mFilterBeta),
  mFilterKernel(anOther.mFilterKernel) {}

Data Binning::process(Data &aData)
{
  Data aNewData = aData;
  if(aData.dimensions.size() != 2)
    throw ProcessException("Binning : Only manage 2D data");
  if(aData.empty())
    throw ProcessException("Binning : Data is empty!");

  {
    std::stringstream info;
    info << "Binning " << mXFactor << " by " << mYFactor << " operation " << mOperation;
    Stat aStat(aNewData,info.str());

    if(mYFactor <= 0 || mXFactor <= 0)
      throw ProcessException("Binning : Factor as not been set");

    switch(mOperation)
    {
    case SUM:
      {
        if(((mXFactor == 2 && mYFactor == 2) ||
            (mXFactor == 4 && mYFactor == 4) ||
            (mXFactor == 8 && mYFactor == 8) ||
            (mXFactor == 16 && mYFactor == 16) ||
            (mXFactor == 32 && mYFactor == 32)) && // Factor 2 (Most used)
           !(aData.dimensions[0] % mXFactor) &&
           !(aData.dimensions[1] % mYFactor))
          {
            if(!_processingInPlaceFlag)
              {
                int aNewSize = aData.size() / (mYFactor * mXFactor);
                Buffer *aNewBuffer = new Buffer(aNewSize);
                aNewData.setBuffer(aNewBuffer);
                aNewBuffer->unref();
              }

            switch(aData.type)
            {
            case Data::UINT8:
              _binning2x2<unsigned char>(aData,aNewData,mXFactor);break;
            case Data::UINT16:
              _binning2x2<unsigned short>(aData,aNewData,mXFactor);break;
            case Data::UINT32:
              _binning2x2<unsigned int>(aData,aNewData,mXFactor);break;
            default:
              throw ProcessException("Binning : Data type not managed");
              break;
            }
          }
        else      // DEFAULT case is not optimized
          {
            int newWidth = aNewData.dimensions[0] / mXFactor;
            int newHeight = aNewData.dimensions[1] / mYFactor;
            int aNewSize = aData.depth() * newWidth * newHeight;
            Buffer *aNewBuffer = new Buffer(aNewSize);
            aNewData.setBuffer(aNewBuffer);
            aNewBuffer->unref();
            memset(aNewData.data(),0,aNewSize);
            aNewData.dimensions[0] /= mXFactor;
            aNewData.dimensions[1] /= mYFactor;

            switch(aData.type)
            {
            case Data::UINT8:
              _default_binning<unsigned char>(aData,aNewData,mXFactor,mYFactor);break;
            case Data::UINT16:
              _default_binning<unsigned short>(aData,aNewData,mXFactor,mYFactor);break;
            case Data::UINT32:
              _default_binning<unsigned int>(aData,aNewData,mXFactor,mYFactor);break;
            default:
              throw ProcessException("Binning : Data type not managed");
              break;
            }
            if(_processingInPlaceFlag) {
              memcpy(aData.data(),aNewData.data(),aNewData.size());
              aData.dimensions[0] = newWidth;
              aData.dimensions[1] = newHeight;
              return aData;
            }
      }
        break;
      }
    case MEAN:
    {
      if(_processingInPlaceFlag)
        {
          aNewData.dimensions[0] /= mXFactor;
          aNewData.dimensions[1] /= mYFactor;
        }
      else
        {
          int newWidth = aNewData.dimensions[0] / mXFactor;
          int newHeight = aNewData.dimensions[1] / mYFactor;
          int aNewSize = aData.depth() * newWidth * newHeight;
          Buffer *aNewBuffer = new Buffer(aNewSize);
          aNewData.setBuffer(aNewBuffer);
          aNewBuffer->unref();
          memset(aNewData.data(),0,aNewSize);
          aNewData.dimensions[0] /= mXFactor;
          aNewData.dimensions[1] /= mYFactor;
        }

      switch(aData.type)
      {
      case Data::UINT8:
        _mean_binning<unsigned char, short>(aData,aNewData,mXFactor,mYFactor);break;
      case Data::UINT16:
        _mean_binning<unsigned short, int>(aData,aNewData,mXFactor,mYFactor);break;
      case Data::UINT32:
        _mean_binning<unsigned int, long int>(aData,aNewData,mXFactor,mYFactor);break;
      default:
        throw ProcessException("Binning : Data type not managed");
        break;
      }
      break;
    }
    case ANTIALIAS:
    case MEAN_ANTIALIAS:
    {
      int newWidth = aData.dimensions[0] / mXFactor;
      int newHeight = aData.dimensions[1] / mYFactor;
      if(newWidth < 1 || newHeight < 1)
        throw ProcessException("Binning : image smaller than binning factor");

      std::vector<double> aXKernel = getEffectiveKernel(mXFactor);
      std::vector<double> aYKernel = getEffectiveKernel(mYFactor);

      // The filter footprint is larger than the bin: always use a new buffer
      int aNewSize = aData.depth() * newWidth * newHeight;
      Buffer *aNewBuffer = new Buffer(aNewSize);
      aNewData.setBuffer(aNewBuffer);
      aNewBuffer->unref();
      aNewData.dimensions[0] = newWidth;
      aNewData.dimensions[1] = newHeight;

      switch(aData.type)
      {
      case Data::UINT8:
        _antialias_binning<unsigned char,float>(aData,aNewData,mXFactor,mYFactor,aXKernel,aYKernel);break;
      case Data::INT8:
        _antialias_binning<signed char,float>(aData,aNewData,mXFactor,mYFactor,aXKernel,aYKernel);break;
      case Data::UINT16:
        _antialias_binning<unsigned short,float>(aData,aNewData,mXFactor,mYFactor,aXKernel,aYKernel);break;
      case Data::INT16:
        _antialias_binning<short,float>(aData,aNewData,mXFactor,mYFactor,aXKernel,aYKernel);break;
      case Data::UINT32:
        _antialias_binning<unsigned int,double>(aData,aNewData,mXFactor,mYFactor,aXKernel,aYKernel);break;
      case Data::INT32:
        _antialias_binning<int,double>(aData,aNewData,mXFactor,mYFactor,aXKernel,aYKernel);break;
      case Data::FLOAT:
        _antialias_binning<float,float>(aData,aNewData,mXFactor,mYFactor,aXKernel,aYKernel);break;
      case Data::DOUBLE:
        _antialias_binning<double,double>(aData,aNewData,mXFactor,mYFactor,aXKernel,aYKernel);break;
      default:
        throw ProcessException("Binning : Data type not managed");
        break;
      }

      if(_processingInPlaceFlag)
        {
          memcpy(aData.data(),aNewData.data(),aNewData.size());
          aData.dimensions[0] = newWidth;
          aData.dimensions[1] = newHeight;
          return aData;
        }
      break;
    }
    default:
      throw ProcessException("Binning : Operation not managed");
      break;
    }
  }
  return aNewData;
}

