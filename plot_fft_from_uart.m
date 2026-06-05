% Plot weighted HPS spectrum frames sent by the STM32.
%
% Expected MCU frame:
%   HPS:v0,v1,v2,...,v512\r\n
% It also accepts a bare CSV frame:
%   v0,v1,v2,...,v512\r\n
%
% This script parses the serial byte stream directly instead of using
% readline(), so it can resync when MATLAB starts in the middle of a frame.

clear; clc;

port = "COM8";
baudrate = 256000;

sampleRateHz = 4000;
fftSize = 1024;
binCount = fftSize / 2 + 1;

xAxisMode = "bin";       % "bin" or "frequency"
maxBufferedChars = 60000;
statusPeriodSeconds = 2;
debugPreviewPeriodSeconds = 2;

header = 'HPS:';
crChar = char(13);
lfChar = newline;

dev = serialport(port, baudrate, "Timeout", 0.05);
flush(dev);

if xAxisMode == "frequency"
    xData = (0:(binCount - 1)) * sampleRateHz / fftSize;
    xLabelText = "Frequency (Hz)";
else
    xData = 0:(binCount - 1);
    xLabelText = "FFT bin";
end

figureHandle = figure("Name", "STM32 HPS Spectrum");
barHandle = bar(xData, zeros(1, binCount), 0.85);
grid on;
title("Weighted HPS spectrum");
xlabel(xLabelText);
ylabel("Weighted log-HPS score");
xlim([xData(1), xData(end)]);
ylim([-0.05, 1.0]);

rxBuffer = '';
frameCount = 0;
droppedFrameCount = 0;
lastStatusTime = tic;
lastDebugPreviewTime = tic;

fprintf("Listening on %s at %d baud...\n", port, baudrate);
fprintf("Close the figure window or press Ctrl+C to stop.\n");

while ishandle(figureHandle)
    bytesAvailable = dev.NumBytesAvailable;

    if bytesAvailable > 0
        newBytes = read(dev, bytesAvailable, "uint8");
        rxBuffer = [rxBuffer, char(newBytes(:).')]; %#ok<AGROW>
    else
        pause(0.005);
    end

    if numel(rxBuffer) > maxBufferedChars
        rxBuffer = rxBuffer((end - maxBufferedChars + 1):end);
        droppedFrameCount = droppedFrameCount + 1;
    end

    while true
        lineEnd = regexp(rxBuffer, '[\r\n]', 'once');
        if isempty(lineEnd)
            break;
        end

        frameLine = rxBuffer(1:(lineEnd - 1));
        rxBuffer = rxBuffer((lineEnd + 1):end);
        while ~isempty(rxBuffer) && (rxBuffer(1) == lfChar || rxBuffer(1) == crChar)
            rxBuffer = rxBuffer(2:end);
        end

        if isempty(strtrim(frameLine))
            continue;
        end

        values = parseHpsFrame(frameLine, header);

        if numel(values) ~= binCount
            if toc(lastDebugPreviewTime) >= debugPreviewPeriodSeconds
                fprintf("Ignored line with %u values. Raw line: [%s]\n", ...
                        numel(values), printablePreview(frameLine, 240));
                lastDebugPreviewTime = tic;
            end

            droppedFrameCount = droppedFrameCount + 1;
            continue;
        end

        frameCount = frameCount + 1;
        barHandle.YData = values;

        title(sprintf("Weighted HPS spectrum, frame %u", frameCount));
        drawnow limitrate;
    end

    if toc(lastStatusTime) >= statusPeriodSeconds
        fprintf("Frames: %u, dropped: %u, buffered chars: %u, bytes waiting: %u\n", ...
                frameCount, droppedFrameCount, numel(rxBuffer), dev.NumBytesAvailable);
        lastStatusTime = tic;
    end
end

clear dev;

function values = parseHpsFrame(frameLine, header)
    values = [];

    frameLine = strtrim(frameLine);

    if startsWith(frameLine, header)
        payload = frameLine((numel(header) + 1):end);
    else
        payload = frameLine;
    end

    if isempty(payload)
        return;
    end

    validChars = isstrprop(payload, 'digit') | ...
                 payload == ',' | payload == '.' | payload == '-' | ...
                 payload == '+' | payload == 'e' | payload == 'E';
    if ~all(validChars)
        return;
    end

    parts = split(string(payload), ",");
    parsed = str2double(parts).';

    if any(isnan(parsed))
        return;
    end

    values = parsed;
end

function text = printablePreview(rawText, maxLength)
    if numel(rawText) > maxLength
        rawText = rawText(1:maxLength);
    end

    rawText = strrep(rawText, char(13), '<CR>');
    rawText = strrep(rawText, newline, '<LF>');

    printable = rawText >= 32 & rawText <= 126;
    rawText(~printable) = '?';

    text = rawText;
end
