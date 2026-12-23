__attribute__((used, section(".probe.abi")))
const unsigned char abi_layout[] = {
    sizeof(char),       _Alignof(char),
    sizeof(short),      _Alignof(short),
    sizeof(int),        _Alignof(int),
    sizeof(long),       _Alignof(long),
    sizeof(long long),  _Alignof(long long),
    sizeof(void *),     _Alignof(void *),
    sizeof(float),      _Alignof(float),
    sizeof(double),     _Alignof(double),
    sizeof(long double), _Alignof(long double)
};
