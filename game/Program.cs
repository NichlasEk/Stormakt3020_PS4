using System.Buffers.Binary;
using System.Runtime.InteropServices;

const int Width = 400, Height = 280;
var sprites = SpritePack.LoadDefault() ?? throw new FileNotFoundException("stormakt3020.wfsa");
var audio = new StormaktMusicLoop();
var game = new StormaktGame(Width, Height, sprites, audio);
using var input = Console.OpenStandardInput();
using var output = Console.OpenStandardOutput();
byte[] packet = new byte[24];
uint[] frame = new uint[Width * Height];
for (ulong tick = 0; ; tick++)
{
    input.ReadExactly(packet);
    uint buttons = BinaryPrimitives.ReadUInt32LittleEndian(packet);
    var pad = new ControllerInput(buttons, BitConverter.ToInt16(packet, 4), BitConverter.ToInt16(packet, 6));
    var pointer = new RtsPointer(BitConverter.ToInt32(packet, 8), BitConverter.ToInt32(packet, 12),
        BitConverter.ToUInt32(packet, 16), packet[20] != 0, (packet[21] & 1) != 0, (packet[21] & 2) != 0,
        (sbyte)packet[22], (sbyte)packet[23]);
    game.Step(buttons, pointer, pad);
    game.Render(frame, tick);
    output.Write(MemoryMarshal.AsBytes(frame.AsSpan()));
    audio.Flush(output);
    output.Flush();
}
