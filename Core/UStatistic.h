/* ***********************************************************
@Copyright Aleksandr Bakshiev, 2012.
E-mail:        alexab@ailab.ru
Url:           http://ailab.ru

This file is part of the project: RDK

File License:       New BSD License
Project License:    New BSD License
See file license.txt for more information
*********************************************************** */
#ifndef UStatisticH
#define UStatisticH

//#include "../../UNet.h"
#include <errno.h>
#include <memory>
#include <type_traits>
#include <QUuid>
#include <QDir>
#include "../../../Rdk/Core/Utilities/Recording/FileRecording.h"
#include "../../../Rdk/Deploy/Include/rdk.h"

namespace RDK {

class RDK_LIB_TYPE UStatistic: public UNet, public Recording::IRecordingComponent
{
public:
bool IsRecordingParameter(const std::string& name) const override {return name=="RecordingFormat";}
UProperty<int,UStatistic,ptPubParameter> RecordingFormat;
UProperty<std::string,UStatistic,ptPubState> RecordingState;
virtual void ValidateRawRecording() {
 if(RecordingFormat.GetData()!=1 || NumSkipSteps.GetData()!=0 || TimeInterval.GetData()!=0. || ManualModeEnabled.GetData())
  throw Recording::TraceError("raw_recording_rejects_skip_interval_or_manual_mode");
}
virtual void RecordingFailure(const std::string& reason) {RecordingState="recording_invalid:"+reason;}
virtual bool HasRecordingSession() {return false;}
protected: // 
//    
UProperty<std::string,UStatistic, ptPubParameter> SavePath;

///    
UProperty<std::string,UStatistic, ptPubParameter> PrefixName;

//     /    Reset
UProperty<bool,UStatistic, ptPubParameter> SubFolderAfterResetFlag;

///        ("StatisticLog"  )
///   SubFolderAfterResetFlag 
UProperty<bool,UStatistic, ptPubParameter> ForceCreateSavePath;

//         
UProperty<bool,UStatistic, ptPubParameter> TimeToFileNameFlag;

//        
UProperty<bool,UStatistic, ptPubParameter> OrderIndexToFileNameFlag;

//         
UProperty<int,UStatistic, ptPubParameter> NumSkipSteps;

public:
//     
UProperty<bool,UStatistic, ptPubParameter> ManualModeEnabled;

//  
UProperty<double,UStatistic, ptPubParameter> TimeInterval;

public: // 
// ,       
UProperty<bool,UStatistic, ptPubParameter> ManualModeSwitch;


protected: //  
int OldTimeStamp;

///     ,     
///    
int CurrentFileNameNumber;

// , ,    Reset.
bool ResetFlag;

//     
std::string CurrentPath;

//   
std::string CurrentFileName;

///    
int CurrentFileIndex;

int CurrentStep;

//   
double PrevTime;

public: // 
// ---------------------
//   
// ---------------------
UStatistic(void);
virtual ~UStatistic(void);
// ---------------------

// ---------------------
//   
// ---------------------
bool SetSavePath(const std::string &value);
bool SetPrefixName(const std::string &value);
bool SetSubFolderAfterResetFlag(bool value);
bool SetTimeInterval(const double &value);
// ---------------------

// ---------------------
//  
// ---------------------
// ---------------------

// ---------------------
// 
// ---------------------
//bool operator () (UBitmap &input, UBitmap &output);
// ---------------------


// --------------------------
//     
// --------------------------
protected:
//        
virtual bool ADefault(void);

//     
//   
//    Reset()   Ready  true
//    
virtual bool ABuild(void);

//      
virtual bool AReset(void);

//    
virtual bool ACalculate(void);
// --------------------------

// --------------------------
//      
// --------------------------
protected:
//        
virtual bool AFSDefault(void)=0;

//     
//   
//    Reset()   Ready  true
//    
virtual bool AFSBuild(void)=0;

//      
virtual bool AFSReset(void)=0;

//    
virtual bool AFSCalculate(void)=0;
// --------------------------
};

template<class T>
class UStatisticMatrix: public RDK::UStatistic, public Recording::IRecordingSessionClient
{
private:
std::unique_ptr<Recording::FileRecording> OwnedRecording;
std::shared_ptr<Recording::RecordingSession> ExternalRecording;
std::vector<std::uint64_t> RecordingStreams;
std::vector<std::pair<int,int>> RecordingShapes;
std::vector<bool> RecordingActive;
Recording::RecordingSession* RecordingSessionPtr() {
 return ExternalRecording?ExternalRecording.get():OwnedRecording?&OwnedRecording->Session():nullptr;
}
void CloseRecordingTrials(const char* reason,bool clear=false) {
 if(auto* session=RecordingSessionPtr())for(std::size_t i=0;i<RecordingStreams.size();++i)if(RecordingStreams[i] && RecordingActive[i]) {
  session->EndObservation(RecordingStreams[i],{{"complete",false},{"valid",false},{"reason",reason}});
  RecordingActive[i]=false;
 }
 if(clear){RecordingStreams.clear();RecordingShapes.clear();RecordingActive.clear();}
}
bool RecordMatrices() {
 if(RecordingState.GetData().find("recording_invalid:")==0)return true;
 try {
  ValidateRawRecording();
  if(!RecordingSessionPtr()) {
   const auto directory=QString::fromStdString(Environment->GetCurrentDataDir()+SavePath.GetData());
   if(!QDir().mkpath(directory))throw Recording::TraceError("recording_directory_failed");
   const auto path=QDir(directory).filePath("statistic-"+QUuid::createUuid().toString(QUuid::WithoutBraces)+".nmrec");
   OwnedRecording=std::make_unique<Recording::FileRecording>(path,QJsonObject{{"owner",QString::fromStdString(GetName())},{"role","statistic"}});
  }
  auto* session=RecordingSessionPtr();
  if(RecordingStreams.size()!=InputMatrixData->size()) {
   CloseRecordingTrials("input_count_changed",true);
   RecordingStreams.resize(InputMatrixData->size());RecordingShapes.resize(InputMatrixData->size(),{-1,-1});
   RecordingActive.resize(InputMatrixData->size(),false);
  }
  for(std::size_t i=0;i<InputMatrixData->size();++i) {
   const auto& matrix=InputMatrixData[i];const auto shape=std::make_pair(matrix.GetRows(),matrix.GetCols());
   if(shape.first<=0 || shape.second<=0)throw Recording::TraceError("empty_statistic_matrix");
   if(RecordingShapes[i]!=shape) {
    if(RecordingStreams[i] && RecordingActive[i])session->EndObservation(RecordingStreams[i],{{"complete",false},{"valid",false},{"reason","shape_changed"}});
    Recording::TraceSchema schema;
    if constexpr(std::is_same_v<T,double>)schema.type=Recording::ValueType::Float64;
    else if constexpr(std::is_same_v<T,int> && sizeof(int)==4)schema.type=Recording::ValueType::Int32;
    else throw Recording::TraceError("unsupported_statistic_recording_scalar");
    schema.dimensions={std::uint64_t(shape.first),std::uint64_t(shape.second)};
    schema.channels.append(QJsonObject{{"name","matrix"},{"units","native_model_units"},
     {"source",QString::fromStdString(GetName())+".InputMatrixData["+QString::number(qulonglong(i))+"]"}});
    RecordingStreams[i]=session->RegisterStream(schema);RecordingShapes[i]=shape;
    RecordingActive[i]=false;
   }
   if(!RecordingActive[i]) {
    session->BeginTrial(RecordingStreams[i],{{"matrix_index",double(i)},{"rows",shape.first},{"columns",shape.second}});
    RecordingActive[i]=true;
   }
   if constexpr(std::is_same_v<T,double>) {
    session->AppendDoubleSource(RecordingStreams[i],GetTime().GetDoubleTime(),std::size_t(shape.first)*std::size_t(shape.second),
     [&](std::size_t index){return matrix(int(index/std::size_t(shape.second)),int(index%std::size_t(shape.second)));});
   } else if constexpr(std::is_same_v<T,int> && sizeof(int)==4) {
    session->AppendIntSource(RecordingStreams[i],GetTime().GetDoubleTime(),std::size_t(shape.first)*std::size_t(shape.second),
     [&](std::size_t index){return matrix(int(index/std::size_t(shape.second)),int(index%std::size_t(shape.second)));});
   }
   if(session->Status().invalid)throw Recording::TraceError(session->Status().reason);
  }
  RecordingState="recording";
 } catch(const std::exception& e){RecordingFailure(e.what());}
 return true;
}
public:
bool RecordingRequested() override {return RecordingFormat.GetData()!=0;}
bool HasRecordingSession() override {return RecordingSessionPtr()!=nullptr;}
void ValidateRawRecording() override {
 UStatistic::ValidateRawRecording();
 if(AverageMode.GetData()!=0)throw Recording::TraceError("raw_recording_rejects_average_mode");
}
void RecordingFailure(const std::string& reason) override {
 UStatistic::RecordingFailure(reason);
 if(auto* session=RecordingSessionPtr())session->Invalidate(reason);
}
void SetRecordingSession(std::shared_ptr<Recording::RecordingSession> session) override {
 if(session) {
  ValidateRawRecording();
  if(session->Status().invalid || session->Status().closed)throw Recording::TraceError("statistic_session_not_writable");
 }
 if(ExternalRecording==session)return;
 FinishRecording();
 if(RecordingState.GetData().find("recording_invalid:")==0)throw Recording::TraceError(RecordingState.GetData());
 ExternalRecording=std::move(session);RecordingState=ExternalRecording?"attached":"closed";
}
void FinishRecording() override {
 if(RecordingState.GetData().find("recording_invalid:")==0)return;
 try {
  CloseRecordingTrials("controlled_close_no_scientific_window",true);
  if(OwnedRecording){OwnedRecording->Close({{"execution","closed"}});OwnedRecording.reset();}
  RecordingState="closed";
 }catch(const std::exception& e){RecordingFailure(e.what());}
}
void DetachRecordingSession() noexcept override {
 FinishRecording();ExternalRecording.reset();
 RecordingStreams.clear();RecordingShapes.clear();RecordingActive.clear();
}
public: // 
///      
/// 0 -  
/// 1 -   
UProperty<int,UStatisticMatrix<T>, ptPubParameter> SaveMode;

/// Mode for saving statistics
/// 0 - save to file
/// 1 - save to file for each iteration
UProperty<int,UStatisticMatrix<T>, ptPubParameter> AverageMode;

/// Number of iterations for averaging
UProperty<int,UStatisticMatrix<T>, ptPubParameter> AverageNumber;

/// Input pair for averaging statistics
UProperty<std::pair<std::string,std::string>,UStatisticMatrix<T>, ptPubParameter> AverageInput;

///        
UProperty<bool,UStatisticMatrix<T>, ptPubParameter> WriteTimeStampFlag;

///    ,       
UProperty<bool,UStatisticMatrix<T>, ptPubParameter> WriteTimeFromResetFlag;

///          
UProperty<bool,UStatisticMatrix<T>, ptPubParameter> WriteSourceTimeStampFlag;

///       
UProperty<bool,UStatisticMatrix<T>, ptPubParameter> WriteModelTimeStampFlag;

///        
UProperty<bool,UStatisticMatrix<T>, ptPubParameter> WriteIndexFlag;

///         
UProperty<bool,UStatisticMatrix<T>, ptPubParameter> ExcludeModelFileName;

///     
UProperty<int,UStatisticMatrix<T>, ptPubState > CurrentAverageNumber;




protected: //  
///   
UProperty<std::vector<MDMatrix<T>>,UStatisticMatrix<T>, ptPubInput> InputMatrixData;

time_t StartTime;
bool first_calc;

protected: // 
///   
std::vector<UEPtr<fstream> > LogFiles;

std::vector<std::string> LogFileNames;

std::vector<MDMatrix<T> > Average;

int CurrentIndex;

public: // 
// ---------------------
//   
// ---------------------
UStatisticMatrix(void);
virtual ~UStatisticMatrix(void);
// ---------------------

// ---------------------
//  
// ---------------------
//     
virtual UStatisticMatrix<T>* New(void);
// ---------------------

// ----------------------
//  
// ----------------------
protected:
// ---------------------

// --------------------------
//      
// --------------------------
protected:
//        
virtual bool AFSDefault(void);

//     
//   
//    Reset()   Ready  true
//    
virtual bool AFSBuild(void);

//      
virtual bool AFSReset(void);

//    
virtual bool AFSCalculate(void);
// --------------------------
};


// ---------------------
//   
// ---------------------
template<class T>
UStatisticMatrix<T>::UStatisticMatrix(void)
: SaveMode("SaveMode",this),
  AverageMode("AverageMode",this),
  AverageNumber("AverageNumber",this),
  AverageInput("AverageInput",this),
  WriteTimeStampFlag("WriteTimeStampFlag",this),
  WriteTimeFromResetFlag("WriteTimeFromResetFlag",this),
  WriteSourceTimeStampFlag("WriteSourceTimeStampFlag",this),
  WriteModelTimeStampFlag("WriteModelTimeStampFlag",this),
  WriteIndexFlag("WriteIndexFlag",this),
  ExcludeModelFileName("ExcludeModelFileName",this),
  CurrentAverageNumber("CurrentAverageNumber",this),
  InputMatrixData("InputMatrixData",this)
{
 CurrentIndex=0;
}

template<class T>
UStatisticMatrix<T>::~UStatisticMatrix(void)
{
 for(size_t i=0;i<LogFiles.size();i++)
 {
  if(LogFiles[i])
  {
   LogFiles[i]->flush();
   LogFiles[i]->close();
   delete LogFiles[i];
  }
 }
}
// ---------------------


// ---------------------
//  
// ---------------------
//     
template<class T>
UStatisticMatrix<T>* UStatisticMatrix<T>::New(void)
{
 return new UStatisticMatrix<T>;
}
// ---------------------

// ---------------------
// 
// ---------------------
// ---------------------


// ----------------------
//  
// ----------------------
// ---------------------

// --------------------------
//      
// --------------------------
//        
template<class T>
bool UStatisticMatrix<T>::AFSDefault(void)
{
 AverageMode=0;
 AverageNumber=5;
 WriteIndexFlag=true;
 WriteTimeStampFlag=false;
 WriteSourceTimeStampFlag=false;
 ExcludeModelFileName=true;
 WriteModelTimeStampFlag=false;
 WriteTimeFromResetFlag=false;
 return true;
}

//     
//   
//    Reset()   Ready  true
//    
template<class T>
bool UStatisticMatrix<T>::AFSBuild(void)
{
 return true;
}

//      
template<class T>
bool UStatisticMatrix<T>::AFSReset(void)
{
 CloseRecordingTrials("reset");
  for(size_t i=0;i<LogFiles.size();i++)
  {
   if(LogFiles[i])
   {
	LogFiles[i]->flush();
	LogFiles[i]->close();
	delete LogFiles[i];
   }
  }
  LogFiles.clear();
  LogFileNames.clear();
 Average.clear();
 CurrentAverageNumber=0;
 CurrentIndex=0;
 first_calc = true;
 return true;
}

//    
template<class T>
bool UStatisticMatrix<T>::AFSCalculate(void)
{
 if(RecordingFormat.GetData()==1)return RecordMatrices();
 if(first_calc)
 {
	StartTime = time(NULL);
	first_calc = false;
 }
 if(InputMatrixData->size() == 0)
 {
  return true;
 }

/* if(ResetFlag)
 {
  for(size_t i=0;i<LogFiles.size();i++)
  {
   if(LogFiles[i])
   {
	LogFiles[i]->flush();
	LogFiles[i]->close();
	std::string filename;
	GetCItem(i).Item->GetLongName(Owner,filename);
	UIProperty* property=0;
	GetCItem(i).Item->FindOutputProperty(GetCItem(i).Index, property);
	if(property)
	{
	 filename+=std::string(".")+property->GetName()+std::string(".txt");
	 filename=CurrentPath+std::string("/")+filename;
	 LogFiles[i]->open(filename.c_str(),ios::out | ios::trunc);
	}
   }
  }

 }  */

 if(InputMatrixData->size()<LogFiles.size())
 {
  for(size_t i=InputMatrixData->size();i<LogFiles.size();i++)
  {
   LogFiles[i]->close();
   delete LogFiles[i];
  }
  LogFiles.resize(InputMatrixData->size());
  LogFileNames.resize(LogFiles.size());
 }
 else
 if(InputMatrixData->size()>LogFiles.size())
 {
  std::vector<UCItem> c_items;
  UConnector::GetCItem("InputMatrixData", c_items);
  size_t curr_size=LogFiles.size();
  LogFiles.resize(InputMatrixData->size());
  LogFileNames.resize(LogFiles.size());
  for(size_t i=curr_size;i<LogFiles.size();i++)
  {
   LogFiles[i] = new fstream;
   std::string filename;
   if(!c_items[i].Item)
	continue;
   c_items[i].Item->GetFullName(filename);
   if(ExcludeModelFileName)
   {
	std::string::size_type pos=filename.find_first_of(".");
	if(pos != std::string::npos)
	{
     filename.erase(0, pos+1);
    }
   }

   UIPropertyOutput* property=0;
   UEPtr<UItem> item=dynamic_cast<UItem*>(c_items[i].Item);
   if(!item)
    continue;
   item->FindOutputProperty(c_items[i].Name, property);
   if(property)
   {
	filename+=std::string(".")+property->GetName()+std::string(".txt");
	filename=CurrentPath+std::string("/")+filename;
	LogFiles[i]->open(filename.c_str(),ios::out | ios::trunc);
	if(LogFiles[i]->fail() || !LogFiles[i]->is_open())
	{
	 LogMessage(RDK_EX_WARNING, std::string("Can't open statistic file: ")+filename+std::string(" reason: ")+strerror(errno));
	}
    LogFileNames[i]=filename;
   }
  }
 }

 switch(AverageMode)
 {
 case 0:
 {
  std::string result;
  for(size_t i=0;i<InputMatrixData->size();i++)
  {
   result.resize(0);

   if(WriteIndexFlag)
   {
    result=sntoa(CurrentIndex,8);
   }

   if(!result.empty())
    result+=std::string(" ");

   if(WriteTimeStampFlag)
   {
    time_t time_data;
    time(&time_data);
    result+=get_text_time(time_data,'.',':')+std::string(" AvgN=\t")+sntoa(*CurrentAverageNumber);
   }

   if(WriteSourceTimeStampFlag)
   {
    result+=RDK::sntoa(GetTime().GetSourceCurrentGlobalTime()*86400.0*1000.0);
    result+=std::string(" ");
   }

   if(WriteTimeFromResetFlag)
   {
    time_t curr_time = time(NULL);
    time_t tme = curr_time - StartTime;
    time_t hrs = tme/3600;
    time_t min = (tme%3600)/60;
    time_t sec = tme%60;

    //       
    std::stringstream ss;
    if(hrs<10)
     ss<<"0";
    ss<<hrs<<":";
    if(min<10)
     ss<<"0";
    ss<<min<<":";
    if(sec<10)
     ss<<"0";

    ss<<sec;
    std::string tim = ss.str();

    result+= tim+std::string(" ");
   }

   if(WriteModelTimeStampFlag)
   {
    result+=RDK::sntoa(GetTime().GetDoubleTime(),20);
    result+=std::string(" ");
   }

   if(SaveMode == 0)
   {
    result+="\t";
    const MDMatrix<T> &matrix=InputMatrixData[i];
    for(int n=0;n<matrix.GetRows();n++)
    {
     for(int m=0;m<matrix.GetCols();m++)
     {
      result+=sntoa(matrix(n,m));
      result+="\t\t";
     }
    }
    result+="\n";
   }
   else
   {
    result+="\n";
    const MDMatrix<T> &matrix=InputMatrixData[i];
    for(int n=0;n<matrix.GetRows();n++)
    {
     for(int m=0;m<matrix.GetCols();m++)
     {
      result+=sntoa(matrix(n,m));
      result+="\t\t";
     }
     result+="\n";
    }
   }

   if(LogFiles[i]->is_open())
   {
    LogFiles[i]->write(result.c_str(),result.size());
    LogFiles[i]->flush();
    LogFiles[i]->close();
    LogFiles[i]->open(LogFileNames[i].c_str(),ios::out | ios::app);
    if(LogFiles[i]->fail() || !LogFiles[i]->is_open())
    {
     LogMessage(RDK_EX_WARNING, std::string("Can't open statistic file: ")+LogFileNames[i]+std::string(" reason: ")+strerror(errno));
    }
   }
//   else
//	LogMessage(RDK_EX_WARNING, std::string("Write to statistic file failed: ")+sntoa(i));

  }
 }
 break;

 case 1:
 {
  if(Average.size()<InputMatrixData->size())
  {
   Average.resize(InputMatrixData->size());
   for(size_t i=0;i<InputMatrixData->size();i++)
   {
    Average[i].Resize(InputMatrixData[i].GetRows(),InputMatrixData[i].GetCols());
   }
  }
  for(size_t i=0;i<InputMatrixData->size();i++)
  {
   Average[i]+=InputMatrixData[i];
  }
  ++(*CurrentAverageNumber);

  if(CurrentAverageNumber == AverageNumber.GetData() && AverageNumber>0)
  {
   for(size_t i=0;i<Average.size();i++)
    Average[i]/=T(CurrentAverageNumber);

   std::string result;
   for(size_t i=0;i<InputMatrixData->size();i++)
   {
    result.resize(0);

    if(WriteIndexFlag)
    {
     result=sntoa(CurrentIndex,8);
    }

    if(!result.empty())
     result+=std::string(" ");

    if(WriteTimeStampFlag)
    {
     time_t time_data;
     time(&time_data);
   //	 std::string new_file_name;
     result+=get_text_time(time_data,'.',':')+std::string(" AvgN=\t")+sntoa(CurrentAverageNumber.GetData());
    }

      if(WriteSourceTimeStampFlag)
      {
       result+=RDK::sntoa(GetTime().GetSourceCurrentGlobalTime()*86400.0*1000.0);
       result+=std::string(" ");
      }

      if(WriteTimeFromResetFlag)
      {
       time_t curr_time = time(NULL);
       time_t tme = curr_time - StartTime;
       time_t hrs = tme/3600;
       time_t min = (tme%3600)/60;
       time_t sec = tme%60;

       //       
       std::stringstream ss;
       if(hrs<10)
        ss<<"0";
       ss<<hrs<<":";
       if(min<10)
        ss<<"0";
       ss<<min<<":";
       if(sec<10)
        ss<<"0";

       ss<<sec;
       std::string tim = ss.str();

       result+= tim+std::string(" ");
      }

      if(WriteModelTimeStampFlag)
      {
       result+=RDK::sntoa(GetTime().GetDoubleTime(),20);
       result+=std::string(" ");
      }

    if(SaveMode == 0)
    {
     result+="\t";
     MDMatrix<T> &matrix=Average[i];
     for(int n=0;n<matrix.GetRows();n++)
     {
      for(int m=0;m<matrix.GetCols();m++)
      {
       result+=sntoa(matrix(n,m));
       result+="\t\t";
      }
     }
     result+="\n";
    }
    else
    {
     result+="\n";
     MDMatrix<T> &matrix=Average[i];
     for(int n=0;n<matrix.GetRows();n++)
     {
      for(int m=0;m<matrix.GetCols();m++)
      {
       result+=sntoa(matrix(n,m));
       result+="\t\t";
      }
      result+="\n";
     }
    }

    if(LogFiles[i]->is_open())
    {
     LogFiles[i]->write(result.c_str(),result.size());
     LogFiles[i]->flush();
     LogFiles[i]->close();
     LogFiles[i]->open(LogFileNames[i].c_str(),ios::out | ios::app);
     if(LogFiles[i]->fail() || !LogFiles[i]->is_open())
     {
         LogMessage(RDK_EX_WARNING, std::string("Can't open statistic file: ")+LogFileNames[i]+std::string(" reason: ")+strerror(errno));
     }
    }
   }
   CurrentAverageNumber=0;
   for(size_t i=0;i<Average.size();i++)
    Average[i].ToZero();
  }
 }
 break;

 case 2:
 {
  if(Average.size()<InputMatrixData->size())
  {
   Average.resize(InputMatrixData->size());
   for(size_t i=0;i<InputMatrixData->size();i++)
   {
    Average[i].Resize(InputMatrixData[i].GetRows(),InputMatrixData[i].GetCols());
    Average[i]+=InputMatrixData[i];
   }
  }
  ++(*CurrentAverageNumber);

  if(CurrentAverageNumber == AverageNumber.GetData() && AverageNumber>0)
  {
   for(size_t i=0;i<Average.size();i++)
    Average[i]/=T(CurrentAverageNumber);

   std::string result;
   for(size_t i=0;i<InputMatrixData->size();i++)
   {
    result.resize(0);
    if(WriteIndexFlag)
    {
     result=sntoa(CurrentIndex,8);
    }

    if(!result.empty())
       result+=std::string(" ");

    if(WriteTimeStampFlag)
    {
     time_t time_data;
     time(&time_data);
   //	 std::string new_file_name;
     result+=get_text_time(time_data,'.',':');
       result+=std::string(" ");
    }

    if(WriteSourceTimeStampFlag)
    {
     result+=RDK::sntoa(GetTime().GetSourceCurrentGlobalTime()*86400.0*1000.0);
       result+=std::string(" ");
    }

    if(WriteTimeFromResetFlag)
    {
     time_t curr_time = time(NULL);
     time_t tme = curr_time - StartTime;
     time_t hrs = tme/3600;
     time_t min = (tme%3600)/60;
     time_t sec = tme%60;

     //       
     std::stringstream ss;
     if(hrs<10)
     ss<<"0";
     ss<<hrs<<":";
     if(min<10)
     ss<<"0";
     ss<<min<<":";
     if(sec<10)
     ss<<"0";

     ss<<sec;
     std::string tim = ss.str();

     result+= tim+std::string(" ");
    }

    if(WriteModelTimeStampFlag)
    {
     result+=RDK::sntoa(GetTime().GetDoubleTime(),20);
     result+=std::string(" ");
    }

    if(SaveMode == 0)
    {
     result+="\t";
     MDMatrix<T> &matrix=Average[i];
     for(int n=0;n<matrix.GetRows();n++)
     {
      for(int m=0;m<matrix.GetCols();m++)
      {
       result+=sntoa(matrix(n,m));
       result+="\t\t";
      }
     }
     result+="\n";
    }
    else
    {
     result+="\n";
     MDMatrix<T> &matrix=Average[i];
     for(int n=0;n<matrix.GetRows();n++)
     {
      for(int m=0;m<matrix.GetCols();m++)
      {
       result+=sntoa(matrix(n,m));
       result+="\t\t";
      }
      result+="\n";
     }
    }

    if(LogFiles[i]->is_open())
    {
     LogFiles[i]->write(result.c_str(),result.size());
     LogFiles[i]->flush();
     LogFiles[i]->close();
     LogFiles[i]->open(LogFileNames[i].c_str(),ios::out | ios::app);
     if(LogFiles[i]->fail() || !LogFiles[i]->is_open())
     {
      LogMessage(RDK_EX_WARNING, std::string("Can't open statistic file: ")+LogFileNames[i]+std::string(" reason: ")+strerror(errno));
     }
    }
   }
   CurrentAverageNumber=0;
   for(size_t i=0;i<Average.size();i++)
    Average[i].ToZero();
  }
 }
 break;
 }

 ++CurrentIndex;
 return true;
}
// --------------------------

}
//---------------------------------------------------------------------------
#endif
