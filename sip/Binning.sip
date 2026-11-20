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
namespace Tasks
{
  class Binning :  LinkTask
  {
%TypeHeaderCode
#include "processlib/Binning.h"
#include "processlib/ProcessExceptions.h"
%End
  public:
    enum Operation {SUM,MEAN,ANTIALIAS,MEAN_ANTIALIAS};
    virtual Data process(Data&);
    int mXFactor;
    int mYFactor;
    Tasks::Binning::Operation mOperation;

    int mFilterNumTaps;
    double mFilterCutoff;
    double mFilterBeta;

    void setFilterKernel(SIP_PYOBJECT);
%MethodCode
    std::vector<double> aKernel;
    PyObject *aSeq = PySequence_Fast(a0,"kernel must be a sequence of numbers");
    if(!aSeq)
      sipIsErr = 1;
    else
      {
        Py_ssize_t aSize = PySequence_Fast_GET_SIZE(aSeq);
        PyObject **anItems = PySequence_Fast_ITEMS(aSeq);
        aKernel.reserve(aSize);
        for(Py_ssize_t i = 0;i < aSize && !sipIsErr;++i)
          {
            double aValue = PyFloat_AsDouble(anItems[i]);
            if(aValue == -1. && PyErr_Occurred())
              sipIsErr = 1;
            else
              aKernel.push_back(aValue);
          }
        Py_DECREF(aSeq);
      }
    if(!sipIsErr)
      {
        try
          {
            sipCpp->setFilterKernel(aKernel);
          }
        catch(ProcessException &e)
          {
            PyErr_SetString(PyExc_ValueError,e.getErrMsg().c_str());
            sipIsErr = 1;
          }
      }
%End

    SIP_PYLIST getFilterKernel() const;
%MethodCode
    const std::vector<double> &aKernel = sipCpp->getFilterKernel();
    sipRes = PyList_New(aKernel.size());
    for(size_t i = 0;sipRes && i < aKernel.size();++i)
      PyList_SET_ITEM(sipRes,i,PyFloat_FromDouble(aKernel[i]));
%End

    SIP_PYLIST getEffectiveKernel(int) const;
%MethodCode
    try
      {
        std::vector<double> aKernel = sipCpp->getEffectiveKernel(a0);
        sipRes = PyList_New(aKernel.size());
        for(size_t i = 0;sipRes && i < aKernel.size();++i)
          PyList_SET_ITEM(sipRes,i,PyFloat_FromDouble(aKernel[i]));
      }
    catch(ProcessException &e)
      {
        PyErr_SetString(PyExc_ValueError,e.getErrMsg().c_str());
        sipIsErr = 1;
      }
%End

    static SIP_PYLIST firwin(int numtaps,double cutoff,double beta = 6.20426);
%MethodCode
    try
      {
        std::vector<double> aKernel = Tasks::Binning::firwin(a0,a1,a2);
        sipRes = PyList_New(aKernel.size());
        for(size_t i = 0;sipRes && i < aKernel.size();++i)
          PyList_SET_ITEM(sipRes,i,PyFloat_FromDouble(aKernel[i]));
      }
    catch(ProcessException &e)
      {
        PyErr_SetString(PyExc_ValueError,e.getErrMsg().c_str());
        sipIsErr = 1;
      }
%End
  };
};
