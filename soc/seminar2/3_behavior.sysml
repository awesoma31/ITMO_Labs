// Этап 3. Поведение:
//  - State Machine: система целиком + каждый основной блок
//  - Sequence: обработка кадра, тревога, защищённая загрузка, настройка зон

package Stage3_Behavior {
    private import ScalarValues::*;
    private import Stage1_Requirements::*;
    private import Stage2_Structure::*;

    // ================= Сигналы =================
    attribute def PowerOn;
    attribute def BootDone;
    attribute def BadSignature;
    attribute def StartCmd;
    attribute def ConfigCmd;
    attribute def ConfigApplied;
    attribute def NewFirmware;
    attribute def FirmwareWritten;
    attribute def PersonDetected;
    attribute def NoPeople;
    attribute def PersonInZone;
    attribute def OperatorAck;
    attribute def OverTemp;
    attribute def TempNormal;
    attribute def ResetCmd;

    // ================= Система =================
    state def SystemStates {
        attribute signaturesValid : Boolean;
        attribute zoneActive : Boolean;

        entry; then Off;

        state Off;
        state Boot {
            entry action checkBootRom;       // проверка Boot ROM
            do action loadOsAndWeights;      // загрузка ОС и весов НС
        }
        state Ready;
        state Monitoring {
            entry; then Idle;
            state Idle     { do action detectSlow; }      // детекция 5 кадр/с, стрим
            state Tracking { do action detectAndTrack; }  // детекция 15 кадр/с, трекинг
            state Alarm {
                entry action raiseAlarm;                  // событие + реле
                do action recordClip;                     // запись фрагмента
            }
            transition first Idle     accept PersonDetected then Tracking;
            transition first Tracking accept NoPeople       then Idle;
            transition first Tracking accept PersonInZone if zoneActive then Alarm;
            transition first Alarm    accept OperatorAck    then Tracking;
        }
        state Overheat { entry action lowerFrequencies; } // DVFS
        state Setup    { entry action applySettings; }
        state Update   { do action writeFlash; }
        state Fault    { do action safeMode; }

        transition first Off        accept PowerOn        then Boot;
        transition first Boot       accept BootDone if signaturesValid then Ready;
        transition first Boot       accept BadSignature   then Fault;
        transition first Ready      accept StartCmd       then Monitoring;
        transition first Ready      accept ConfigCmd      then Setup;
        transition first Ready      accept NewFirmware    then Update;
        transition first Monitoring accept OverTemp       then Overheat;
        transition first Overheat   accept TempNormal     then Monitoring;
        transition first Monitoring accept ConfigCmd      then Setup;
        transition first Setup      accept ConfigApplied  then Monitoring;
        transition first Update     accept FirmwareWritten then Boot;
        transition first Fault      accept ResetCmd       then Boot;
    }

    // ================= Приёмник MIPI CSI-2 + ISP =================
    attribute def Enable;
    attribute def SensorReady;
    attribute def LightChanged;
    attribute def ParamsApplied;
    attribute def BufferBusy;
    attribute def FrameDropped;
    attribute def Stop;

    state def IspStates {
        entry; then Off;
        state Off;
        state SensorSetup { entry action writeSensorRegsI2c; }
        state Streaming {
            do action debayerDenoiseWdrScale;
            exit action frameToDdrAndIrq;
        }
        state Adjust3A { do action exposureWhiteBalanceFocus; }
        state Overflow;

        transition first Off         accept Enable        then SensorSetup;
        transition first SensorSetup accept SensorReady   then Streaming;
        transition first Streaming   accept LightChanged  then Adjust3A;
        transition first Adjust3A    accept ParamsApplied then Streaming;
        transition first Streaming   accept BufferBusy    then Overflow;
        transition first Overflow    accept FrameDropped  then Streaming;
        transition first Streaming   accept Stop          then Off;
    }

    // ================= NPU =================
    attribute def DomainOn;
    attribute def WeightsLoaded;
    attribute def NewImage;
    attribute def ResultReady;
    attribute def IdleTimeout;   // простой больше 1 с
    attribute def Timeout;
    attribute def NpuReset;

    state def NpuStates {
        entry; then PowerGated;
        state PowerGated;
        state LoadModel { do action copyWeightsFromDdr; }
        state NpuReady;
        state Inference {
            do action runConvLayersInt8;
            exit action personsToDdr;
        }
        state NpuError;

        transition first PowerGated accept DomainOn      then LoadModel;
        transition first LoadModel  accept WeightsLoaded then NpuReady;
        transition first NpuReady   accept NewImage      then Inference;
        transition first Inference  accept ResultReady do action irqToCpu then NpuReady;
        transition first NpuReady   accept IdleTimeout   then PowerGated;
        transition first Inference  accept Timeout       then NpuError;
        transition first NpuError   accept NpuReset      then LoadModel;
    }

    // ================= Процессорный кластер: трек человека =================
    attribute def Matched;
    attribute def Missed;
    attribute def Confirmed;     // найден 3 кадра подряд
    attribute def Expired;       // нет детекции больше 2 с

    state def TrackStates {
        entry; then NewTrack;
        state NewTrack;
        state Active {
            do action checkZonesAndLines;
        }
        state Lost {
            do action predictPosition;
        }
        state Deleted;

        transition first NewTrack accept Confirmed then Active;
        transition first NewTrack accept Missed    then Deleted;
        transition first Active   accept Matched do action updateKalman then Active;
        transition first Active   accept Missed    then Lost;
        transition first Lost     accept Matched   then Active;
        transition first Lost     accept Expired   then Deleted;
        transition first Deleted then done;
    }

    // ================= VPU =================
    attribute def OpenStream;
    attribute def ParamsSet;
    attribute def GopEnd;
    attribute def IFrameDone;
    attribute def OutputFull;
    attribute def OutputFree;
    attribute def CloseStream;

    state def VpuStates {
        entry; then VpuIdle;
        state VpuIdle;
        state VpuInit  { entry action setCodecBitrateGop; }
        state Encoding { do action encodePFramesH265; }
        state IFrame;
        state DropFrame;

        transition first VpuIdle   accept OpenStream  then VpuInit;
        transition first VpuInit   accept ParamsSet   then Encoding;
        transition first Encoding  accept GopEnd      then IFrame;
        transition first IFrame    accept IFrameDone  then Encoding;
        transition first Encoding  accept OutputFull  then DropFrame;
        transition first DropFrame accept OutputFree  then Encoding;
        transition first Encoding  accept CloseStream then VpuIdle;
    }

    // ================= Контроллер Ethernet =================
    attribute def CableIn;
    attribute def CableOut;
    attribute def SpeedAgreed;
    attribute def TxQueued;
    attribute def TxDone;
    attribute def RxPacket;
    attribute def RxStored;

    state def EthernetStates {
        entry; then LinkDown;
        state LinkDown;
        state Negotiation { do action phyAutoNegotiation; }
        state LinkUp {
            entry; then EthIdle;
            state EthIdle;
            state Transmit;
            state Receive;
            transition first EthIdle  accept TxQueued then Transmit;
            transition first Transmit accept TxDone   then EthIdle;
            transition first EthIdle  accept RxPacket then Receive;
            transition first Receive  accept RxStored then EthIdle;
        }
        transition first LinkDown    accept CableIn     then Negotiation;
        transition first Negotiation accept SpeedAgreed then LinkUp;
        transition first LinkUp      accept CableOut    then LinkDown;
    }

    // ================= PMU =================
    attribute def SleepCmd;
    attribute def WakeUp;

    state def PmuStates {
        entry; then Normal;
        state Normal     { do action fullFrequency; }     // CPU 1.6 ГГц, NPU включён
        state LowPower   { do action npuAt5Fps; }         // NPU 5 кадр/с, 2 ядра CPU
        state Throttling { do action reduceFreq30pct; }   // частоты -30 %
        state Sleep      { do action gateAllDomains; }

        transition first Normal     accept NoPeople       then LowPower;
        transition first LowPower   accept PersonDetected then Normal;
        transition first Normal     accept OverTemp       then Throttling;
        transition first Throttling accept TempNormal     then Normal;
        transition first LowPower   accept SleepCmd       then Sleep;
        transition first Sleep      accept WakeUp         then Normal;
    }

    // ================= Sequence: обработка кадра =================
    item def IrqSignal;

    occurrence def FrameProcessing {
        part sensor : VideoSensor          { event occurrence sendRaw; }
        part csi    : CsiReceiver          { event occurrence recvRaw; event occurrence writeRaw; event occurrence irqIsp; }
        part ddrc   : DdrController        { event occurrence storeRaw; event occurrence storeYuv; event occurrence storePersons; event occurrence storeH265; }
        part isp    : ISP                  { event occurrence gotIrq; event occurrence writeYuv; event occurrence notifyNpu; event occurrence notifyVpu; }
        part npu    : NPU                  { event occurrence gotImg; event occurrence writePersons; event occurrence irqCpu; }
        part cpu    : CpuCluster           { event occurrence gotIrq; event occurrence sendTracks; }
        part g2d    : Accel2D              { event occurrence gotTracks; }
        part vpu    : VPU                  { event occurrence gotImg; event occurrence writeH265; event occurrence notifyEth; }
        part eth    : EthernetController   { event occurrence gotStream; event occurrence sendRtsp; }
        part vms    : VmsServer            { event occurrence recvRtsp; }

        message raw       of RawImage   from sensor.sendRaw    to csi.recvRaw;
        message rawToDdr  of RawImage   from csi.writeRaw      to ddrc.storeRaw;
        message csiIrq    of IrqSignal  from csi.irqIsp        to isp.gotIrq;
        message yuvToDdr  of YuvImage   from isp.writeYuv      to ddrc.storeYuv;
        message toNpu     of IrqSignal  from isp.notifyNpu     to npu.gotImg;
        message persToDdr of Persons    from npu.writePersons  to ddrc.storePersons;
        message npuIrq    of IrqSignal  from npu.irqCpu        to cpu.gotIrq;
        message tracksOut of Tracks     from cpu.sendTracks    to g2d.gotTracks;
        message toVpu     of IrqSignal  from isp.notifyVpu     to vpu.gotImg;
        message h265ToDdr of H265Stream from vpu.writeH265     to ddrc.storeH265;
        message toEth     of IrqSignal  from vpu.notifyEth     to eth.gotStream;
        message rtsp      of H265Stream from eth.sendRtsp      to vms.recvRtsp;

        first raw then rawToDdr;
        first rawToDdr then csiIrq;
        first csiIrq then yuvToDdr;
        first yuvToDdr then toNpu;
        first toNpu then persToDdr;
        first persToDdr then npuIrq;
        first npuIrq then tracksOut;
        first yuvToDdr then toVpu;      // видеоветка идёт параллельно детекции
        first toVpu then h265ToDdr;
        first h265ToDdr then toEth;
        first toEth then rtsp;
    }

    // ================= Sequence: тревога =================
    item def RelayCmd;
    item def Ack;

    occurrence def AlarmSequence {
        part cpu      : CpuCluster         { event occurrence relayOn; event occurrence sendEvent; event occurrence startRecord; event occurrence gotAck; event occurrence relayOff; }
        part gpio     : GpioController     { event occurrence onCmd; event occurrence offCmd; }
        part eth      : EthernetController { event occurrence gotEvent; event occurrence sendEvent; event occurrence gotAck; event occurrence irqCpu; }
        part sdc      : SdController       { event occurrence recordCmd; }
        part vms      : VmsServer          { event occurrence gotEvent; event occurrence notify; event occurrence gotAck; event occurrence sendAck; }
        part operator : Operator           { event occurrence gotNotify; event occurrence sendAck; }

        message relayOnMsg  of RelayCmd   from cpu.relayOn      to gpio.onCmd;
        message eventToEth  of AlarmEvent from cpu.sendEvent    to eth.gotEvent;
        message eventToVms  of AlarmEvent from eth.sendEvent    to vms.gotEvent;
        message notifyOp    of AlarmEvent from vms.notify       to operator.gotNotify;
        message recordMsg   of H265Stream from cpu.startRecord  to sdc.recordCmd;
        message ackToVms    of Ack        from operator.sendAck to vms.gotAck;
        message ackToEth    of Ack        from vms.sendAck      to eth.gotAck;
        message ackIrq      of IrqSignal  from eth.irqCpu       to cpu.gotAck;
        message relayOffMsg of RelayCmd   from cpu.relayOff     to gpio.offCmd;

        first relayOnMsg then eventToEth;
        first eventToEth then eventToVms;
        first eventToVms then notifyOp;
        first eventToEth then recordMsg;
        first notifyOp then ackToVms;
        first ackToVms then ackToEth;
        first ackToEth then ackIrq;
        first ackIrq then relayOffMsg;
    }

    // ================= Sequence: защищённая загрузка =================
    item def ReadCmd;
    item def CheckCmd;
    item def InitCmd;

    occurrence def SecureBootSequence {
        part rom  : BootRom            { event occurrence readLoader; event occurrence checkLoader; event occurrence gotOk; event occurrence initDdr; event occurrence startCpu; }
        part sec  : SecurityEngine     { event occurrence gotCheck1; event occurrence ok1; event occurrence gotCheck2; event occurrence ok2; }
        part qspi : QspiController     { event occurrence gotRead1; event occurrence gotRead2; }
        part ddrc : DdrController      { event occurrence gotInit; }
        part cpu  : CpuCluster         { event occurrence started; event occurrence readOs; event occurrence checkOs; event occurrence gotOk; event occurrence loadNpu; event occurrence setupSensor; event occurrence netUp; }
        part npu  : NPU                { event occurrence gotWeights; }
        part i2c  : I2cController      { event occurrence gotSetup; }
        part eth  : EthernetController { event occurrence gotUp; }

        message readLoaderMsg  of ReadCmd  from rom.readLoader  to qspi.gotRead1;
        message checkLoaderMsg of CheckCmd from rom.checkLoader to sec.gotCheck1;
        message okLoader       of Ack      from sec.ok1         to rom.gotOk;
        message initDdrMsg     of InitCmd  from rom.initDdr     to ddrc.gotInit;
        message startCpuMsg    of InitCmd  from rom.startCpu    to cpu.started;
        message readOsMsg      of ReadCmd  from cpu.readOs      to qspi.gotRead2;
        message checkOsMsg     of CheckCmd from cpu.checkOs     to sec.gotCheck2;
        message okOs           of Ack      from sec.ok2         to cpu.gotOk;
        message loadNpuMsg     of Firmware from cpu.loadNpu     to npu.gotWeights;
        message setupSensorMsg of Settings from cpu.setupSensor to i2c.gotSetup;
        message netUpMsg       of InitCmd  from cpu.netUp       to eth.gotUp;

        first readLoaderMsg then checkLoaderMsg;
        first checkLoaderMsg then okLoader;        // подпись верна (иначе — безопасный режим)
        first okLoader then initDdrMsg;
        first initDdrMsg then startCpuMsg;
        first startCpuMsg then readOsMsg;
        first readOsMsg then checkOsMsg;
        first checkOsMsg then okOs;
        first okOs then loadNpuMsg;
        first loadNpuMsg then setupSensorMsg;
        first setupSensorMsg then netUpMsg;
    }

    // ================= Sequence: настройка зон =================
    occurrence def ZoneSetupSequence {
        part installer : Installer          { event occurrence sendCfg; event occurrence gotOk; }
        part eth       : EthernetController { event occurrence gotCfg; event occurrence irqCpu; event occurrence gotOk; event occurrence sendOk; }
        part cpu       : CpuCluster         { event occurrence gotIrq; event occurrence setThreshold; event occurrence setIsp; event occurrence save; event occurrence reply; }
        part npu       : NPU                { event occurrence gotThreshold; }
        part isp       : ISP                { event occurrence gotParams; }
        part qspi      : QspiController     { event occurrence gotSave; }

        message cfgIn        of Settings  from installer.sendCfg to eth.gotCfg;
        message cfgIrq       of IrqSignal from eth.irqCpu        to cpu.gotIrq;
        message thresholdMsg of Settings  from cpu.setThreshold  to npu.gotThreshold;
        message ispMsg       of Settings  from cpu.setIsp        to isp.gotParams;
        message saveMsg      of Settings  from cpu.save          to qspi.gotSave;
        message replyMsg     of Ack       from cpu.reply         to eth.gotOk;
        message okOut        of Ack       from eth.sendOk        to installer.gotOk;

        first cfgIn then cfgIrq;
        first cfgIrq then thresholdMsg;
        first thresholdMsg then ispMsg;
        first ispMsg then saveMsg;
        first saveMsg then replyMsg;
        first replyMsg then okOut;
    }
}
