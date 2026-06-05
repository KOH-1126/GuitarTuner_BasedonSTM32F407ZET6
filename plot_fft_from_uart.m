% Receive FFT magnitude frames from UART and plot them as a bar chart.
%
% Expected MCU output:
%   Send 513 magnitude values for one FFT frame.
%   The script accepts comma/space/tab separated values, optional text prefix,
%   and frames split across multiple UART lines.
%
% Example accepted lines:
%   FFT: 12,34,56,78,...
%   12 34 56 78 ...
%   bin0=12, bin1=34, bin2=56

clear; clc;

%% User settings
port = "COM8";
baudrate = 256000;

sampleRateHz = 4000;
fftSize = 1024;
binCount = fftSize / 2 + 1;

maxPlotFrequencyHz = 500;
serialTimeoutSeconds = 2;
xAxisMode = "bin";   % "bin" or "frequency"

%% Serial setup
dev = serialport(port, baudrate, "Timeout", serialTimeoutSeconds);
configureTerminator(dev, "LF");
flush(dev);

freqAxisHz = (0:binCount - 1) * sampleRateHz / fftSize;

if xAxisMode == "frequency"
    xAxis = freqAxisHz;
    xLabelText = "Frequency (Hz)";
    xLimit = [0 sampleRateHz / 2];
else
    xAxis = 0:binCount - 1;
    xLabelText = "FFT bin";
    xLimit = [0 binCount - 1];
end

figure("Name", "FFT Magnitude From UART");
barHandle = bar(xAxis, zeros(1, binCount));
grid on;
xlabel(xLabelText);
ylabel("Magnitude");
title("FFT magnitude before HPS");
xlim(xLimit);

frameValues = [];
frameIndex = 0;

disp("Listening on " + port + " at " + baudrate + " baud...");
disp("Close the figure window or press Ctrl+C to stop.");

%% Receive loop
while isvalid(barHandle)
    if dev.NumBytesAvailable == 0
        pause(0.02);
        continue;
    end

    line = readline(dev);
    values = parseNumericLine(line);

    if isempty(values)
        continue;
    end

    frameValues = [frameValues, values]; %#ok<AGROW>

    while numel(frameValues) >= binCount
        magnitude = frameValues(1:binCount);
        frameValues = frameValues(binCount + 1:end);

        frameIndex = frameIndex + 1;
        set(barHandle, "YData", magnitude);
        if xAxisMode == "frequency"
            title(sprintf("FFT magnitude before HPS, frame %d", frameIndex));
        else
            title(sprintf("FFT magnitude before HPS, frame %d, %.4f Hz/bin", ...
                          frameIndex, sampleRateHz / fftSize));
        end
        drawnow limitrate;
    end
end

clear dev;

function values = parseNumericLine(line)
    text = char(line);
    tokens = regexp(text, "[-+]?\d*\.?\d+(?:[eE][-+]?\d+)?", "match");

    if isempty(tokens)
        values = [];
        return;
    end

    values = str2double(tokens);
    values = values(~isnan(values));
end
