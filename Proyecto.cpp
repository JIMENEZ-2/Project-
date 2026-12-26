#include <algorithm>
#include <cctype>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using namespace std;

const string USUARIO_ADMIN = "admin";
const string CLAVE_ADMIN = "admin123";
const long long LIMITE_REVISION_FINANZAS_CENTAVOS = 400000000LL;

bool datoValido(const string& dato) {
    return !dato.empty();
}

bool idNumerico(const string& id) {
    if (id.empty()) return false;
    for (size_t i = 0; i < id.size(); ++i) {
        if (!isdigit(static_cast<unsigned char>(id[i]))) return false;
    }
    return true;
}

bool leerId(const string& mensaje, string& id) {
    while (true) {
        cout << mensaje;
        if (!getline(cin, id)) return false;
        if (idNumerico(id)) return true;
        cout << "El ID debe contener solo numeros.\n";
    }
}

bool convertirMonto(const string& texto, long long& centavos) {
    const size_t separador = texto.find_first_of(".,");
    if (texto.empty() ||
        (separador != string::npos &&
         texto.find_first_of(".,", separador + 1) != string::npos)) {
        return false;
    }

    const string unidades = separador == string::npos
        ? texto : texto.substr(0, separador);
    const string decimales = separador == string::npos
        ? string() : texto.substr(separador + 1);
    if (unidades.empty() || decimales.size() > 2 ||
        (separador != string::npos && decimales.empty())) {
        return false;
    }

    long long montoUnidades = 0;
    for (size_t i = 0; i < unidades.size(); ++i) {
        if (!isdigit(static_cast<unsigned char>(unidades[i]))) return false;
        const int digito = unidades[i] - '0';
        if (montoUnidades >
            (numeric_limits<long long>::max() - digito) / 10) {
            return false;
        }
        montoUnidades = montoUnidades * 10 + digito;
    }

    int montoDecimales = 0;
    for (size_t i = 0; i < decimales.size(); ++i) {
        if (!isdigit(static_cast<unsigned char>(decimales[i]))) return false;
        montoDecimales = montoDecimales * 10 + (decimales[i] - '0');
    }
    if (decimales.size() == 1) montoDecimales *= 10;

    if (montoUnidades >
        (numeric_limits<long long>::max() - montoDecimales) / 100) {
        return false;
    }
    centavos = montoUnidades * 100 + montoDecimales;
    return centavos > 0;
}

string montoComoTexto(long long centavos) {
    ostringstream texto;
    texto << '$' << centavos / 100 << '.'
          << setw(2) << setfill('0') << centavos % 100;
    return texto.str();
}

string fechaHoraActual() {
    const time_t ahora = time(nullptr);
    const tm* tiempoLocal = localtime(&ahora);
    if (tiempoLocal == nullptr) return "FECHA_NO_DISPONIBLE";
    ostringstream texto;
    texto << put_time(tiempoLocal, "%Y-%m-%d %H:%M:%S");
    return texto.str();
}

class Usuario {
public:
    Usuario(const string& usuario, const string& clave)
        : usuario_(usuario), clave_(clave) {}
    virtual ~Usuario() {}

    bool validarCredenciales(const string& usuario, const string& clave) const {
        return usuario_ == usuario && clave_ == clave;
    }

    const string& nombreUsuario() const { return usuario_; }
    virtual bool esAdministrador() const { return false; }
    virtual bool esTrabajador() const { return false; }
    virtual bool esCliente() const { return false; }
    virtual const char* rol() const = 0;

private:
    string usuario_;
    string clave_;
};

class Administrador : public Usuario {
public:
    Administrador() : Usuario(USUARIO_ADMIN, CLAVE_ADMIN) {}

    bool esAdministrador() const override { return true; }
    const char* rol() const override { return "Administrador"; }
};

class Trabajador : public Usuario {
public:
    Trabajador(const string& id, const string& nombre, const string& puesto,
               const string& usuario, const string& clave)
        : Usuario(usuario, clave), id_(id), nombre_(nombre), puesto_(puesto),
          activo_(true) {}

    bool esTrabajador() const override { return true; }
    const char* rol() const override { return "Trabajador"; }
    const string& id() const { return id_; }
    const string& nombre() const { return nombre_; }
    const string& puesto() const { return puesto_; }
    bool estaActivo() const { return activo_; }

    void actualizarDatos(const string& nombre, const string& puesto) {
        nombre_ = nombre;
        puesto_ = puesto;
    }
    bool desactivar() {
        if (!activo_) return false;
        activo_ = false;
        return true;
    }
    bool activar() {
        if (activo_) return false;
        activo_ = true;
        return true;
    }

private:
    string id_;
    string nombre_;
    string puesto_;
    bool activo_;
};

class Cuenta {
public:
    enum Estado { ACTIVA, SUSPENDIDA };
    enum ResultadoMovimiento {
        MOVIMIENTO_OK,
        NO_AUTORIZADO,
        CUENTA_NO_ENCONTRADA,
        CUENTA_NO_ACTIVA,
        SALDO_INSUFICIENTE,
        MONTO_NO_VALIDO,
        SALDO_EXCEDE_LIMITE,
        MOVIMIENTO_PENDIENTE_FINANZAS,
        SOLICITUD_FINANZAS_RECHAZADA,
        SOLICITUD_FINANZAS_NO_ENCONTRADA,
        CUENTA_ORIGEN_DESTINO_IGUAL,
        DESTINATARIO_NO_ENCONTRADO,
        DESTINATARIO_DUPLICADO,
        DESTINATARIO_INVALIDO,
        PAGO_DATOS_INVALIDOS
    };
    enum ResultadoPrestamo {
        PRESTAMO_SOLICITADO,
        PRESTAMO_APROBADO,
        PRESTAMO_RECHAZADO,
        PAGO_PRESTAMO_OK,
        PRESTAMO_NO_AUTORIZADO,
        PRESTAMO_CUENTA_NO_ENCONTRADA,
        TIPO_NO_ADMITE_PRESTAMO,
        PRESTAMO_CUENTA_NO_ACTIVA,
        PRESTAMO_MONTO_NO_VALIDO,
        SOLICITUD_YA_EXISTE,
        DEUDA_PRESTAMO_PENDIENTE,
        SOLICITUD_NO_ENCONTRADA,
        DEUDA_NO_ENCONTRADA,
        SALDO_INSUFICIENTE_PAGO,
        PAGO_SUPERA_DEUDA,
        PRESTAMO_SALDO_EXCEDE_LIMITE
    };

    struct Movimiento {
        string tipo;
        string concepto;
        long long montoCentavos;
        long long saldoFinalCentavos;
        string fechaHora;
        string canal;
        string referencia;
        string estado;
    };

    explicit Cuenta(const string& numero)
        : numero_(numero), estado_(ACTIVA), saldoCentavos_(0),
          deudaPrestamoCentavos_(0), solicitudPrestamoCentavos_(0),
          siguienteMovimiento_(1) {}
    virtual ~Cuenta() {}

    const string& numero() const { return numero_; }
    bool estaActiva() const { return estado_ == ACTIVA; }
    bool estaSuspendida() const { return estado_ == SUSPENDIDA; }
    long long saldoCentavos() const { return saldoCentavos_; }
    long long deudaPrestamoCentavos() const { return deudaPrestamoCentavos_; }
    long long solicitudPrestamoCentavos() const {
        return solicitudPrestamoCentavos_;
    }
    const vector<Movimiento>& movimientos() const { return movimientos_; }
    bool suspender() {
        if (!estaActiva()) return false;
        estado_ = SUSPENDIDA;
        return true;
    }
    bool reactivar() {
        if (!estaSuspendida()) return false;
        estado_ = ACTIVA;
        return true;
    }
    const char* estadoNombre() const {
        if (estaSuspendida()) return "SUSPENDIDA";
        return "ACTIVA";
    }
    ResultadoMovimiento validarMovimiento(long long montoCentavos,
                                          bool deposito) const {
        if (montoCentavos <= 0) return MONTO_NO_VALIDO;
        if (!estaActiva()) return CUENTA_NO_ACTIVA;
        if (deposito && montoCentavos >
            numeric_limits<long long>::max() - saldoCentavos_) {
            return SALDO_EXCEDE_LIMITE;
        }
        if (!deposito && montoCentavos > saldoCentavos_) {
            return SALDO_INSUFICIENTE;
        }
        return MOVIMIENTO_OK;
    }
    ResultadoMovimiento depositar(
        long long montoCentavos, const string& tipoMovimiento = "Deposito",
        const string& referencia = "", const string& estado = "APLICADA",
        const string& concepto = "") {
        const ResultadoMovimiento validacion =
            validarMovimiento(montoCentavos, true);
        if (validacion != MOVIMIENTO_OK) return validacion;
        saldoCentavos_ += montoCentavos;
        guardarMovimiento(tipoMovimiento, concepto, montoCentavos,
                          referencia, estado);
        return MOVIMIENTO_OK;
    }
    ResultadoMovimiento retirar(
        long long montoCentavos, const string& tipoMovimiento = "Retiro",
        const string& referencia = "", const string& estado = "APLICADA",
        const string& concepto = "") {
        const ResultadoMovimiento validacion =
            validarMovimiento(montoCentavos, false);
        if (validacion != MOVIMIENTO_OK) return validacion;
        saldoCentavos_ -= montoCentavos;
        guardarMovimiento(tipoMovimiento, concepto, montoCentavos,
                          referencia, estado);
        return MOVIMIENTO_OK;
    }
    virtual bool admitePrestamos() const { return false; }
    bool puedeEliminarse() const {
        return deudaPrestamoCentavos_ == 0 &&
            solicitudPrestamoCentavos_ == 0;
    }
    ResultadoPrestamo solicitarPrestamo(long long montoCentavos) {
        if (!admitePrestamos()) return TIPO_NO_ADMITE_PRESTAMO;
        if (!estaActiva()) return PRESTAMO_CUENTA_NO_ACTIVA;
        if (montoCentavos <= 0) return PRESTAMO_MONTO_NO_VALIDO;
        if (solicitudPrestamoCentavos_ > 0) return SOLICITUD_YA_EXISTE;
        if (deudaPrestamoCentavos_ > 0) return DEUDA_PRESTAMO_PENDIENTE;
        solicitudPrestamoCentavos_ = montoCentavos;
        return PRESTAMO_SOLICITADO;
    }
    ResultadoPrestamo resolverSolicitudPrestamo(bool aprobar) {
        if (!admitePrestamos()) return TIPO_NO_ADMITE_PRESTAMO;
        if (solicitudPrestamoCentavos_ == 0) return SOLICITUD_NO_ENCONTRADA;
        if (!aprobar) {
            solicitudPrestamoCentavos_ = 0;
            return PRESTAMO_RECHAZADO;
        }
        if (!estaActiva()) return PRESTAMO_CUENTA_NO_ACTIVA;
        if (solicitudPrestamoCentavos_ >
            numeric_limits<long long>::max() - saldoCentavos_) {
            return PRESTAMO_SALDO_EXCEDE_LIMITE;
        }

        const long long monto = solicitudPrestamoCentavos_;
        saldoCentavos_ += monto;
        deudaPrestamoCentavos_ = monto;
        guardarMovimiento("Prestamo", "Prestamo aprobado", monto,
                          "", "APLICADA");
        solicitudPrestamoCentavos_ = 0;
        return PRESTAMO_APROBADO;
    }
    ResultadoPrestamo pagarPrestamo(long long montoCentavos) {
        if (!admitePrestamos()) return TIPO_NO_ADMITE_PRESTAMO;
        if (!estaActiva()) return PRESTAMO_CUENTA_NO_ACTIVA;
        if (montoCentavos <= 0) return PRESTAMO_MONTO_NO_VALIDO;
        if (deudaPrestamoCentavos_ == 0) return DEUDA_NO_ENCONTRADA;
        if (montoCentavos > saldoCentavos_) return SALDO_INSUFICIENTE_PAGO;
        if (montoCentavos > deudaPrestamoCentavos_) return PAGO_SUPERA_DEUDA;

        saldoCentavos_ -= montoCentavos;
        deudaPrestamoCentavos_ -= montoCentavos;
        guardarMovimiento("Pago", "Pago de prestamo", montoCentavos,
                          "", "APLICADA");
        return PAGO_PRESTAMO_OK;
    }
    virtual const char* tipo() const = 0;

private:
    string numero_;
    Estado estado_;
    long long saldoCentavos_;
    long long deudaPrestamoCentavos_;
    long long solicitudPrestamoCentavos_;
    unsigned long siguienteMovimiento_;
    vector<Movimiento> movimientos_;

    void guardarMovimiento(const string& tipo, const string& concepto,
                           long long montoCentavos, const string& referencia,
                           const string& estado) {
        const string idMovimiento = referencia.empty()
            ? numero_ + "-M" + to_string(siguienteMovimiento_++)
            : referencia;
        movimientos_.push_back(Movimiento{
            tipo, concepto, montoCentavos, saldoCentavos_, fechaHoraActual(),
            "Consola", idMovimiento, estado});
    }
};

class CuentaAhorros : public Cuenta {
public:
    explicit CuentaAhorros(const string& numero) : Cuenta(numero) {}
    const char* tipo() const override { return "Ahorros"; }
};

class CuentaCorriente : public Cuenta {
public:
    explicit CuentaCorriente(const string& numero) : Cuenta(numero) {}
    bool admitePrestamos() const override { return true; }
    const char* tipo() const override { return "Corriente"; }
};

struct Destinatario {
    string alias;
    string nombre;
    string banco;
    string idCliente;
    string numeroCuenta;
    bool interbancario;
};

void imprimirMonto(long long centavos) {
    cout << montoComoTexto(centavos);
}

void mostrarComprobante(const string& operacion, const string& idCliente,
                        const string& nombreCliente, const string& numeroCuenta,
                        long long montoCentavos, long long saldoCentavos) {
    cout << "\n========== COMPROBANTE DE OPERACION ==========\n"
         << "Operacion: " << operacion << '\n'
         << "Cliente: " << nombreCliente << '\n'
         << "ID: " << idCliente << '\n'
         << "Cuenta: " << numeroCuenta << '\n'
         << "Monto: ";
    imprimirMonto(montoCentavos);
    cout << "\nSaldo actual: ";
    imprimirMonto(saldoCentavos);
    cout << "\n================================================\n";
}

struct FiltroMovimientos {
    string fecha;
    string tipo;
    string concepto;
    bool filtrarMonto;
    long long montoCentavos;

    FiltroMovimientos() : filtrarMonto(false), montoCentavos(0) {}
};

string minusculas(const string& texto) {
    string resultado = texto;
    transform(resultado.begin(), resultado.end(), resultado.begin(),
        [](unsigned char caracter) {
            return static_cast<char>(tolower(caracter));
        });
    return resultado;
}

vector<Cuenta::Movimiento> movimientosOrdenados(const Cuenta& cuenta) {
    vector<Cuenta::Movimiento> movimientos = cuenta.movimientos();
    stable_sort(movimientos.begin(), movimientos.end(),
        [](const Cuenta::Movimiento& a, const Cuenta::Movimiento& b) {
            return a.fechaHora < b.fechaHora;
        });
    return movimientos;
}

bool movimientoCumpleFiltro(const Cuenta::Movimiento& movimiento,
                            const FiltroMovimientos& filtro) {
    if (!filtro.fecha.empty() &&
        movimiento.fechaHora.compare(0, filtro.fecha.size(), filtro.fecha) != 0) {
        return false;
    }
    if (filtro.filtrarMonto &&
        movimiento.montoCentavos != filtro.montoCentavos) {
        return false;
    }
    if (!filtro.tipo.empty() && filtro.tipo != "Todos" &&
        minusculas(movimiento.tipo).find(minusculas(filtro.tipo)) ==
            string::npos) {
        return false;
    }
    if (!filtro.concepto.empty() &&
        minusculas(movimiento.concepto).find(minusculas(filtro.concepto)) ==
            string::npos) {
        return false;
    }
    return true;
}

vector<Cuenta::Movimiento> filtrarMovimientos(
    const Cuenta& cuenta, const FiltroMovimientos& filtro) {
    const vector<Cuenta::Movimiento> ordenados = movimientosOrdenados(cuenta);
    vector<Cuenta::Movimiento> resultado;
    for (size_t i = 0; i < ordenados.size(); ++i) {
        if (movimientoCumpleFiltro(ordenados[i], filtro)) {
            resultado.push_back(ordenados[i]);
        }
    }
    return resultado;
}

bool fechaIsoValida(const string& fecha) {
    if (fecha.size() != 10 || fecha[4] != '-' || fecha[7] != '-') {
        return false;
    }
    for (size_t i = 0; i < fecha.size(); ++i) {
        if (i == 4 || i == 7) continue;
        if (!isdigit(static_cast<unsigned char>(fecha[i]))) return false;
    }

    const int anio = (fecha[0] - '0') * 1000 + (fecha[1] - '0') * 100 +
        (fecha[2] - '0') * 10 + fecha[3] - '0';
    const int mes = (fecha[5] - '0') * 10 + fecha[6] - '0';
    const int dia = (fecha[8] - '0') * 10 + fecha[9] - '0';
    if (mes < 1 || mes > 12 || dia < 1) return false;

    const bool bisiesto = anio % 400 == 0 ||
        (anio % 4 == 0 && anio % 100 != 0);
    const int diasPorMes[] = {
        31, bisiesto ? 29 : 28, 31, 30, 31, 30,
        31, 31, 30, 31, 30, 31
    };
    return dia <= diasPorMes[mes - 1];
}

bool capturarFiltroMovimientos(FiltroMovimientos& filtro) {
    string textoMonto, opcion;
    cout << "Fecha (AAAA-MM-DD, Enter para todas): ";
    getline(cin, filtro.fecha);
    if (!filtro.fecha.empty() && !fechaIsoValida(filtro.fecha)) {
        cout << "Fecha no valida. Use el formato AAAA-MM-DD.\n";
        return false;
    }

    cout << "Tipo: 1 Deposito, 2 Retiro, 3 Transferencia, "
         << "4 Prestamo, 5 Pago, Enter Todos: ";
    getline(cin, opcion);
    if (opcion == "1") filtro.tipo = "Deposito";
    else if (opcion == "2") filtro.tipo = "Retiro";
    else if (opcion == "3") filtro.tipo = "Transferencia";
    else if (opcion == "4") filtro.tipo = "Prestamo";
    else if (opcion == "5") filtro.tipo = "Pago";
    else if (opcion.empty()) filtro.tipo = "Todos";
    else {
        cout << "Tipo de movimiento no valido.\n";
        return false;
    }

    cout << "Monto exacto (Enter para todos): ";
    getline(cin, textoMonto);
    if (!textoMonto.empty()) {
        if (!convertirMonto(textoMonto, filtro.montoCentavos)) {
            cout << "Monto no valido.\n";
            return false;
        }
        filtro.filtrarMonto = true;
    }

    cout << "Texto del concepto (Enter para todos): ";
    getline(cin, filtro.concepto);
    return true;
}

void imprimirDetalleMovimiento(const Cuenta::Movimiento& movimiento) {
    cout << "Fecha y hora: " << movimiento.fechaHora
         << "\nReferencia: " << movimiento.referencia
         << "\nTipo: " << movimiento.tipo
         << "\nConcepto: "
         << (movimiento.concepto.empty() ? "-" : movimiento.concepto)
         << "\nMonto: ";
    imprimirMonto(movimiento.montoCentavos);
    cout << "\nSaldo final: ";
    imprimirMonto(movimiento.saldoFinalCentavos);
    cout << "\nCanal: " << movimiento.canal
         << "\nEstado: " << movimiento.estado << '\n';
}

void mostrarListaMovimientos(
    const vector<Cuenta::Movimiento>& movimientos) {
    if (movimientos.empty()) {
        cout << "No hay movimientos que coincidan con los filtros.\n";
        return;
    }
    for (size_t i = 0; i < movimientos.size(); ++i) {
        const Cuenta::Movimiento& movimiento = movimientos[i];
        cout << "  " << movimiento.fechaHora
             << " | " << movimiento.tipo << " | "
             << (movimiento.concepto.empty() ? "-" : movimiento.concepto)
             << " | ";
        imprimirMonto(movimiento.montoCentavos);
        cout << " | Saldo: ";
        imprimirMonto(movimiento.saldoFinalCentavos);
        cout << " | Ref.: " << movimiento.referencia
             << " | " << movimiento.estado << '\n';
    }
}

string campoCsv(const string& valor) {
    string resultado = "\"";
    for (size_t i = 0; i < valor.size(); ++i) {
        if (valor[i] == '"') resultado += '"';
        resultado += valor[i];
    }
    resultado += '"';
    return resultado;
}

bool exportarMovimientosCsv(const Cuenta& cuenta,
                            const FiltroMovimientos& filtro,
                            const string& ruta) {
    ofstream archivo(ruta.c_str(), ios::out | ios::trunc);
    if (!archivo) return false;
    archivo << "Fecha y hora,Referencia,Tipo,Concepto,Monto,Saldo final,Canal,Estado\n";
    const vector<Cuenta::Movimiento> movimientos =
        filtrarMovimientos(cuenta, filtro);
    for (size_t i = 0; i < movimientos.size(); ++i) {
        const Cuenta::Movimiento& movimiento = movimientos[i];
        archivo << campoCsv(movimiento.fechaHora) << ','
                << campoCsv(movimiento.referencia) << ','
                << campoCsv(movimiento.tipo) << ','
                << campoCsv(movimiento.concepto) << ','
                << campoCsv(montoComoTexto(movimiento.montoCentavos)) << ','
                << campoCsv(montoComoTexto(movimiento.saldoFinalCentavos)) << ','
                << campoCsv(movimiento.canal) << ','
                << campoCsv(movimiento.estado) << '\n';
    }
    archivo.close();
    return static_cast<bool>(archivo);
}

void mostrarMovimientos(const Cuenta& cuenta) {
    FiltroMovimientos sinFiltro;
    const vector<Cuenta::Movimiento> movimientos =
        filtrarMovimientos(cuenta, sinFiltro);
    cout << "\nMovimientos de " << cuenta.numero() << ":\n";
    if (movimientos.empty() && cuenta.movimientos().empty()) {
        cout << "  No hay movimientos registrados.\n";
        return;
    }
    mostrarListaMovimientos(movimientos);
}

class Cliente : public Usuario {
public:
    Cliente(const string& id, const string& nombre, const string& usuario,
            const string& clave)
        : Usuario(usuario, clave), id_(id), nombre_(nombre) {}

    bool esCliente() const override { return true; }
    const char* rol() const override { return "Cliente"; }
    const string& id() const { return id_; }
    const string& nombre() const { return nombre_; }
    const vector<unique_ptr<Cuenta> >& cuentas() const { return cuentas_; }
    const vector<Destinatario>& destinatarios() const {
        return destinatarios_;
    }

    const Destinatario* buscarDestinatario(const string& alias) const {
        for (size_t i = 0; i < destinatarios_.size(); ++i) {
            if (destinatarios_[i].alias == alias) {
                return &destinatarios_[i];
            }
        }
        return nullptr;
    }

    bool agregarDestinatario(const Destinatario& destinatario) {
        if (buscarDestinatario(destinatario.alias) != nullptr) return false;
        destinatarios_.push_back(destinatario);
        return true;
    }

    void asociarCuenta(unique_ptr<Cuenta> cuenta) {
        cuentas_.push_back(move(cuenta));
    }

    bool puedeIniciarSesion() const {
        for (size_t i = 0; i < cuentas_.size(); ++i) {
            if (cuentas_[i]->estaActiva()) return true;
        }
        return false;
    }

    bool eliminarCuenta(const string& numero, string& tipo) {
        for (vector<unique_ptr<Cuenta> >::iterator i = cuentas_.begin();
             i != cuentas_.end(); ++i) {
            if ((*i)->numero() == numero) {
                if (!(*i)->puedeEliminarse()) return false;
                tipo = (*i)->tipo();
                cuentas_.erase(i);
                return true;
            }
        }
        return false;
    }

    bool suspenderCuenta(const string& numero, string& tipo) {
        for (size_t i = 0; i < cuentas_.size(); ++i) {
            if (cuentas_[i]->numero() == numero && cuentas_[i]->suspender()) {
                tipo = cuentas_[i]->tipo();
                return true;
            }
        }
        return false;
    }

    bool reactivarCuenta(const string& numero, string& tipo) {
        for (size_t i = 0; i < cuentas_.size(); ++i) {
            if (cuentas_[i]->numero() == numero && cuentas_[i]->reactivar()) {
                tipo = cuentas_[i]->tipo();
                return true;
            }
        }
        return false;
    }

    const Cuenta* buscarCuenta(const string& numero) const {
        for (size_t i = 0; i < cuentas_.size(); ++i) {
            if (cuentas_[i]->numero() == numero) return cuentas_[i].get();
        }
        return nullptr;
    }

    Cuenta* buscarCuenta(const string& numero) {
        for (size_t i = 0; i < cuentas_.size(); ++i) {
            if (cuentas_[i]->numero() == numero) return cuentas_[i].get();
        }
        return nullptr;
    }

    Cuenta::ResultadoPrestamo solicitarPrestamo(
        const string& numero, long long montoCentavos) {
        Cuenta* cuenta = buscarCuenta(numero);
        if (cuenta == nullptr) return Cuenta::PRESTAMO_CUENTA_NO_ENCONTRADA;
        return cuenta->solicitarPrestamo(montoCentavos);
    }

    Cuenta::ResultadoPrestamo resolverSolicitudPrestamo(
        const string& numero, bool aprobar, long long& saldoFinalCentavos,
        long long& deudaPrestamoCentavos) {
        Cuenta* cuenta = buscarCuenta(numero);
        if (cuenta == nullptr) return Cuenta::PRESTAMO_CUENTA_NO_ENCONTRADA;
        const Cuenta::ResultadoPrestamo resultado =
            cuenta->resolverSolicitudPrestamo(aprobar);
        saldoFinalCentavos = cuenta->saldoCentavos();
        deudaPrestamoCentavos = cuenta->deudaPrestamoCentavos();
        return resultado;
    }

    Cuenta::ResultadoPrestamo pagarPrestamo(
        const string& numero, long long montoCentavos,
        long long& saldoFinalCentavos, long long& deudaPrestamoCentavos) {
        Cuenta* cuenta = buscarCuenta(numero);
        if (cuenta == nullptr) return Cuenta::PRESTAMO_CUENTA_NO_ENCONTRADA;
        const Cuenta::ResultadoPrestamo resultado =
            cuenta->pagarPrestamo(montoCentavos);
        saldoFinalCentavos = cuenta->saldoCentavos();
        deudaPrestamoCentavos = cuenta->deudaPrestamoCentavos();
        return resultado;
    }

    Cuenta::ResultadoMovimiento registrarMovimiento(
        const string& numero, long long montoCentavos, bool deposito,
        long long& saldoFinalCentavos) {
        for (size_t i = 0; i < cuentas_.size(); ++i) {
            if (cuentas_[i]->numero() == numero) {
                const Cuenta::ResultadoMovimiento resultado = deposito
                    ? cuentas_[i]->depositar(montoCentavos)
                    : cuentas_[i]->retirar(montoCentavos);
                saldoFinalCentavos = cuentas_[i]->saldoCentavos();
                return resultado;
            }
        }
        return Cuenta::CUENTA_NO_ENCONTRADA;
    }

    Cuenta::ResultadoMovimiento validarMovimiento(
        const string& numero, long long montoCentavos, bool deposito) const {
        const Cuenta* cuenta = buscarCuenta(numero);
        if (cuenta == nullptr) return Cuenta::CUENTA_NO_ENCONTRADA;
        return cuenta->validarMovimiento(montoCentavos, deposito);
    }

private:
    string id_;
    string nombre_;
    vector<unique_ptr<Cuenta> > cuentas_;
    vector<Destinatario> destinatarios_;
};

void mostrarCuentas(const vector<unique_ptr<Cuenta> >& cuentas);

class SistemaBancario {
public:
    SistemaBancario()
        : siguienteCuenta_(1), siguienteOperacionFinanzas_(1),
          siguienteTransferencia_(1), siguientePago_(1) {}

    const Usuario* iniciarSesion(const string& usuario, const string& clave) const {
        if (administrador_.validarCredenciales(usuario, clave)) {
            return &administrador_;
        }
        for (size_t i = 0; i < trabajadores_.size(); ++i) {
            if (trabajadores_[i].estaActivo() &&
                trabajadores_[i].validarCredenciales(usuario, clave)) {
                return &trabajadores_[i];
            }
        }
        for (size_t i = 0; i < clientes_.size(); ++i) {
            if (clientes_[i]->validarCredenciales(usuario, clave) &&
                clientes_[i]->puedeIniciarSesion()) {
                return clientes_[i].get();
            }
        }
        return nullptr;
    }

    bool crearTrabajador(const Usuario& actor, const string& id,
                         const string& nombre, const string& puesto,
                         const string& usuario, const string& clave) {
        if (!actor.esAdministrador() || !idNumerico(id) || !datoValido(nombre) ||
            !datoValido(puesto) || !datoValido(usuario) || !datoValido(clave) ||
            idTrabajadorExiste(id) || usuarioExiste(usuario)) {
            return false;
        }
        trabajadores_.push_back(Trabajador(id, nombre, puesto, usuario, clave));
        return true;
    }

    bool editarTrabajador(const Usuario& actor, const string& id,
                          const string& nombre, const string& puesto) {
        Trabajador* trabajador = buscarTrabajador(id);
        if (!actor.esAdministrador() || trabajador == nullptr ||
            !datoValido(nombre) || !datoValido(puesto)) {
            return false;
        }
        trabajador->actualizarDatos(nombre, puesto);
        return true;
    }

    bool eliminarTrabajador(const Usuario& actor, const string& id, string& nombre) {
        if (!actor.esAdministrador()) {
            return false;
        }
        for (vector<Trabajador>::iterator i = trabajadores_.begin();
             i != trabajadores_.end(); ++i) {
            if (i->id() == id) {
                nombre = i->nombre();
                trabajadores_.erase(i);
                return true;
            }
        }
        return false;
    }

    bool desactivarTrabajador(const Usuario& actor, const string& id,
                              string& nombre) {
        if (!actor.esAdministrador()) return false;
        Trabajador* trabajador = buscarTrabajador(id);
        if (trabajador == nullptr) return false;
        nombre = trabajador->nombre();
        return trabajador->desactivar();
    }

    bool activarTrabajador(const Usuario& actor, const string& id,
                           string& nombre) {
        if (!actor.esAdministrador()) return false;
        Trabajador* trabajador = buscarTrabajador(id);
        if (trabajador == nullptr) return false;
        nombre = trabajador->nombre();
        return trabajador->activar();
    }

    bool crearCliente(const Usuario& actor, const string& id, const string& nombre,
                      const string& usuario, const string& clave, int producto) {
        if (!puedeCrearCliente(actor) || !idNumerico(id) || !datoValido(nombre) ||
            !datoValido(usuario) || !datoValido(clave) ||
            producto < 1 || producto > 3 || idClienteExiste(id) ||
            usuarioExiste(usuario)) {
            return false;
        }

        unique_ptr<Cliente> cliente(new Cliente(id, nombre, usuario, clave));
        if (producto == 1 || producto == 3) {
            cliente->asociarCuenta(unique_ptr<Cuenta>(
                new CuentaAhorros(nuevoNumeroCuenta("AH"))));
        }
        if (producto == 2 || producto == 3) {
            cliente->asociarCuenta(unique_ptr<Cuenta>(
                new CuentaCorriente(nuevoNumeroCuenta("CC"))));
        }
        clientes_.push_back(move(cliente));
        return true;
    }

    Cuenta::ResultadoMovimiento registrarDepositoApertura(
        const Usuario& actor, const string& idCliente, const string& tipoCuenta,
        long long montoCentavos, string& nombreCliente, string& numeroCuenta,
        long long& saldoFinalCentavos) {
        if (!puedeCrearCliente(actor)) return Cuenta::NO_AUTORIZADO;
        Cliente* cliente = buscarCliente(idCliente);
        if (cliente == nullptr) return Cuenta::CUENTA_NO_ENCONTRADA;
        nombreCliente = cliente->nombre();
        for (size_t i = 0; i < cliente->cuentas().size(); ++i) {
            if (cliente->cuentas()[i]->tipo() == tipoCuenta) {
                numeroCuenta = cliente->cuentas()[i]->numero();
                return cliente->registrarMovimiento(
                    numeroCuenta, montoCentavos, true, saldoFinalCentavos);
            }
        }
        return Cuenta::CUENTA_NO_ENCONTRADA;
    }

    bool listarClientes(const Usuario& actor) const {
        if (!puedeListarClientes(actor)) {
            return false;
        }
        if (clientes_.empty()) {
            cout << "No hay clientes registrados.\n";
            return true;
        }

        for (size_t i = 0; i < clientes_.size(); ++i) {
            cout << "\nID: " << clientes_[i]->id()
                 << " | Nombre: " << clientes_[i]->nombre()
                 << " | Usuario: " << clientes_[i]->nombreUsuario() << '\n';
            mostrarCuentas(clientes_[i]->cuentas());
        }
        return true;
    }

    bool eliminarCuenta(const Usuario& actor, const string& idCliente,
                        const string& numero, string& nombreCliente, string& tipo) {
        if (!esGerente(actor)) {
            return false;
        }
        for (size_t i = 0; i < operacionesPendientesFinanzas_.size(); ++i) {
            if (operacionesPendientesFinanzas_[i].idCliente == idCliente &&
                operacionesPendientesFinanzas_[i].numeroCuenta == numero) {
                return false;
            }
        }
        Cliente* cliente = buscarCliente(idCliente);
        if (cliente == nullptr) {
            return false;
        }
        nombreCliente = cliente->nombre();
        return cliente->eliminarCuenta(numero, tipo);
    }

    bool suspenderCuenta(const Usuario& actor, const string& idCliente,
                         const string& numero, string& nombreCliente, string& tipo) {
        if (!puedeGestionarEstadoCuenta(actor)) {
            return false;
        }
        Cliente* cliente = buscarCliente(idCliente);
        if (cliente == nullptr) {
            return false;
        }
        nombreCliente = cliente->nombre();
        return cliente->suspenderCuenta(numero, tipo);
    }

    bool reactivarCuenta(const Usuario& actor, const string& idCliente,
                         const string& numero, string& nombreCliente, string& tipo) {
        if (!puedeGestionarEstadoCuenta(actor)) {
            return false;
        }
        Cliente* cliente = buscarCliente(idCliente);
        if (cliente == nullptr) {
            return false;
        }
        nombreCliente = cliente->nombre();
        return cliente->reactivarCuenta(numero, tipo);
    }

    Cuenta::ResultadoMovimiento registrarMovimiento(
        const Usuario& actor, const string& idCliente, const string& numero,
        long long montoCentavos, bool deposito, string& nombreCliente,
        long long& saldoFinalCentavos, string& idSolicitudFinanzas) {
        if (deposito ? !puedeRegistrarDeposito(actor)
                     : !puedeRegistrarRetiro(actor)) {
            return Cuenta::NO_AUTORIZADO;
        }
        Cliente* cliente = buscarCliente(idCliente);
        if (cliente == nullptr) return Cuenta::CUENTA_NO_ENCONTRADA;
        nombreCliente = cliente->nombre();
        if (esCajero(actor) &&
            montoCentavos > LIMITE_REVISION_FINANZAS_CENTAVOS) {
            const Cuenta::ResultadoMovimiento validacion =
                cliente->validarMovimiento(numero, montoCentavos, deposito);
            if (validacion != Cuenta::MOVIMIENTO_OK) return validacion;

            const Trabajador* cajero = trabajadorActor(actor);
            OperacionPendienteFinanzas solicitud;
            solicitud.id = to_string(siguienteOperacionFinanzas_++);
            solicitud.idCliente = idCliente;
            solicitud.numeroCuenta = numero;
            solicitud.montoCentavos = montoCentavos;
            solicitud.deposito = deposito;
            solicitud.idCajero = cajero->id();
            idSolicitudFinanzas = solicitud.id;
            operacionesPendientesFinanzas_.push_back(solicitud);
            return Cuenta::MOVIMIENTO_PENDIENTE_FINANZAS;
        }
        return cliente->registrarMovimiento(
            numero, montoCentavos, deposito, saldoFinalCentavos);
    }

    Cuenta::ResultadoPrestamo solicitarPrestamo(
        const Usuario& actor, const string& numero, long long montoCentavos) {
        const Cliente* solicitante = dynamic_cast<const Cliente*>(&actor);
        if (solicitante == nullptr) return Cuenta::PRESTAMO_NO_AUTORIZADO;
        Cliente* cliente = buscarCliente(solicitante->id());
        if (cliente == nullptr || cliente != solicitante) {
            return Cuenta::PRESTAMO_NO_AUTORIZADO;
        }
        return cliente->solicitarPrestamo(numero, montoCentavos);
    }

    bool listarSolicitudesPrestamo(const Usuario& actor) const {
        if (!esGerente(actor)) return false;
        bool haySolicitudes = false;
        for (size_t i = 0; i < clientes_.size(); ++i) {
            const vector<unique_ptr<Cuenta> >& cuentas = clientes_[i]->cuentas();
            for (size_t j = 0; j < cuentas.size(); ++j) {
                if (cuentas[j]->solicitudPrestamoCentavos() > 0) {
                    haySolicitudes = true;
                    cout << "\nCliente: " << clientes_[i]->nombre()
                         << " | ID: " << clientes_[i]->id()
                         << " | Cuenta: " << cuentas[j]->numero()
                         << " (" << cuentas[j]->tipo() << ") | Solicitud: ";
                    imprimirMonto(cuentas[j]->solicitudPrestamoCentavos());
                    cout << '\n';
                }
            }
        }
        if (!haySolicitudes) cout << "No hay solicitudes de prestamo pendientes.\n";
        return true;
    }

    Cuenta::ResultadoPrestamo resolverSolicitudPrestamo(
        const Usuario& actor, const string& idCliente, const string& numero,
        bool aprobar, string& nombreCliente, long long& saldoFinalCentavos,
        long long& deudaPrestamoCentavos) {
        if (!esGerente(actor)) return Cuenta::PRESTAMO_NO_AUTORIZADO;
        Cliente* cliente = buscarCliente(idCliente);
        if (cliente == nullptr) return Cuenta::PRESTAMO_CUENTA_NO_ENCONTRADA;
        nombreCliente = cliente->nombre();
        return cliente->resolverSolicitudPrestamo(
            numero, aprobar, saldoFinalCentavos, deudaPrestamoCentavos);
    }

    Cuenta::ResultadoPrestamo registrarPagoPrestamo(
        const Usuario& actor, const string& idCliente, const string& numero,
        long long montoCentavos, string& nombreCliente,
        long long& saldoFinalCentavos, long long& deudaPrestamoCentavos) {
        if (!puedeOperarCaja(actor)) return Cuenta::PRESTAMO_NO_AUTORIZADO;
        Cliente* cliente = buscarCliente(idCliente);
        if (cliente == nullptr) return Cuenta::PRESTAMO_CUENTA_NO_ENCONTRADA;
        nombreCliente = cliente->nombre();
        return cliente->pagarPrestamo(
            numero, montoCentavos, saldoFinalCentavos, deudaPrestamoCentavos);
    }

    bool consultarMovimientos(const Usuario& actor, const string& idCliente,
                              const string& numero) const {
        if (!puedeOperarCaja(actor)) return false;
        const Cliente* cliente = buscarCliente(idCliente);
        if (cliente == nullptr) return false;
        const Cuenta* cuenta = cliente->buscarCuenta(numero);
        if (cuenta == nullptr) return false;
        cout << "Cliente: " << cliente->nombre() << '\n';
        mostrarMovimientos(*cuenta);
        return true;
    }

    Cuenta::ResultadoMovimiento registrarDestinatario(
        const Usuario& actor, const Destinatario& destinatario) {
        Cliente* propietario = clienteAutenticado(actor);
        if (propietario == nullptr) return Cuenta::NO_AUTORIZADO;
        if (!datoValido(destinatario.alias) ||
            !datoValido(destinatario.numeroCuenta)) {
            return Cuenta::DESTINATARIO_INVALIDO;
        }
        if (propietario->buscarDestinatario(destinatario.alias) != nullptr) {
            return Cuenta::DESTINATARIO_DUPLICADO;
        }

        Destinatario destinatarioGuardado = destinatario;
        if (destinatario.interbancario) {
            if (!datoValido(destinatario.nombre) ||
                !datoValido(destinatario.banco)) {
                return Cuenta::DESTINATARIO_INVALIDO;
            }
        } else {
            if (!idNumerico(destinatario.idCliente)) {
                return Cuenta::DESTINATARIO_INVALIDO;
            }
            const Cliente* clienteDestino =
                buscarCliente(destinatario.idCliente);
            if (clienteDestino == nullptr) {
                return Cuenta::CUENTA_NO_ENCONTRADA;
            }
            const Cuenta* cuentaDestino =
                clienteDestino->buscarCuenta(destinatario.numeroCuenta);
            if (cuentaDestino == nullptr) {
                return Cuenta::CUENTA_NO_ENCONTRADA;
            }
            if (!cuentaDestino->estaActiva()) {
                return Cuenta::CUENTA_NO_ACTIVA;
            }
            destinatarioGuardado.nombre = clienteDestino->nombre();
            destinatarioGuardado.banco = "Banco Local";
        }

        propietario->agregarDestinatario(destinatarioGuardado);
        return Cuenta::MOVIMIENTO_OK;
    }

    Cuenta::ResultadoMovimiento transferirEntreCuentasPropias(
        const Usuario& actor, const string& cuentaOrigen,
        const string& cuentaDestino, long long montoCentavos,
        string& referencia, long long& saldoOrigenCentavos,
        long long& saldoDestinoCentavos) {
        Cliente* propietario = clienteAutenticado(actor);
        if (propietario == nullptr) return Cuenta::NO_AUTORIZADO;
        if (cuentaOrigen == cuentaDestino) {
            return Cuenta::CUENTA_ORIGEN_DESTINO_IGUAL;
        }

        Cuenta* origen = propietario->buscarCuenta(cuentaOrigen);
        Cuenta* destino = propietario->buscarCuenta(cuentaDestino);
        if (origen == nullptr || destino == nullptr) {
            return Cuenta::CUENTA_NO_ENCONTRADA;
        }

        Cuenta::ResultadoMovimiento validacion =
            origen->validarMovimiento(montoCentavos, false);
        if (validacion != Cuenta::MOVIMIENTO_OK) return validacion;
        validacion = destino->validarMovimiento(montoCentavos, true);
        if (validacion != Cuenta::MOVIMIENTO_OK) return validacion;

        referencia = nuevaReferenciaTransferencia();
        origen->retirar(montoCentavos,
            "Transferencia", referencia, "APLICADA",
            "Enviada a cuenta " + cuentaDestino);
        destino->depositar(montoCentavos,
            "Transferencia", referencia, "APLICADA",
            "Recibida desde cuenta " + cuentaOrigen);
        saldoOrigenCentavos = origen->saldoCentavos();
        saldoDestinoCentavos = destino->saldoCentavos();
        return Cuenta::MOVIMIENTO_OK;
    }

    Cuenta::ResultadoMovimiento transferirADestinatario(
        const Usuario& actor, const string& cuentaOrigen, const string& alias,
        long long montoCentavos, string& referencia,
        long long& saldoOrigenCentavos) {
        Cliente* propietario = clienteAutenticado(actor);
        if (propietario == nullptr) return Cuenta::NO_AUTORIZADO;
        const Destinatario* destinatario =
            propietario->buscarDestinatario(alias);
        if (destinatario == nullptr) {
            return Cuenta::DESTINATARIO_NO_ENCONTRADO;
        }

        Cuenta* origen = propietario->buscarCuenta(cuentaOrigen);
        if (origen == nullptr) return Cuenta::CUENTA_NO_ENCONTRADA;
        Cuenta::ResultadoMovimiento validacion =
            origen->validarMovimiento(montoCentavos, false);
        if (validacion != Cuenta::MOVIMIENTO_OK) return validacion;

        Cuenta* cuentaDestino = nullptr;
        Cliente* clienteDestino = nullptr;
        if (!destinatario->interbancario) {
            clienteDestino = buscarCliente(destinatario->idCliente);
            if (clienteDestino == nullptr) {
                return Cuenta::CUENTA_NO_ENCONTRADA;
            }
            cuentaDestino =
                clienteDestino->buscarCuenta(destinatario->numeroCuenta);
            if (cuentaDestino == nullptr) {
                return Cuenta::CUENTA_NO_ENCONTRADA;
            }
            if (cuentaDestino == origen) {
                return Cuenta::CUENTA_ORIGEN_DESTINO_IGUAL;
            }
            validacion = cuentaDestino->validarMovimiento(montoCentavos, true);
            if (validacion != Cuenta::MOVIMIENTO_OK) return validacion;
        }

        referencia = nuevaReferenciaTransferencia();
        if (destinatario->interbancario) {
            origen->retirar(montoCentavos,
                "Transferencia", referencia, "SIMULADA",
                "Interbancaria simulada a " + destinatario->nombre +
                " | Banco: " + destinatario->banco +
                " | Cuenta: " + destinatario->numeroCuenta);
        } else {
            origen->retirar(montoCentavos,
                "Transferencia", referencia, "APLICADA",
                "Enviada a " + destinatario->nombre +
                " | Cuenta: " + destinatario->numeroCuenta);
            cuentaDestino->depositar(montoCentavos,
                "Transferencia", referencia, "APLICADA",
                "Recibida de " + propietario->nombre() +
                " | Cuenta: " + cuentaOrigen);
        }
        saldoOrigenCentavos = origen->saldoCentavos();
        return Cuenta::MOVIMIENTO_OK;
    }

    Cuenta::ResultadoMovimiento registrarPagoServicio(
        const Usuario& actor, const string& numeroCuenta,
        const string& servicio, const string& referenciaFactura,
        long long montoCentavos, string& referenciaPago,
        long long& saldoFinalCentavos) {
        Cliente* propietario = clienteAutenticado(actor);
        if (propietario == nullptr) return Cuenta::NO_AUTORIZADO;
        if (!datoValido(servicio) ||
            referenciaFactura.find_first_not_of(" \t\r\n") == string::npos) {
            return Cuenta::PAGO_DATOS_INVALIDOS;
        }

        Cuenta* cuenta = propietario->buscarCuenta(numeroCuenta);
        if (cuenta == nullptr) return Cuenta::CUENTA_NO_ENCONTRADA;
        const Cuenta::ResultadoMovimiento validacion =
            cuenta->validarMovimiento(montoCentavos, false);
        if (validacion != Cuenta::MOVIMIENTO_OK) return validacion;

        const string nuevaReferencia = "PG" + to_string(siguientePago_++);
        const Cuenta::ResultadoMovimiento resultado = cuenta->retirar(
            montoCentavos, "Pago", nuevaReferencia, "SIMULADA",
            "Servicio: " + servicio + " | Factura: " + referenciaFactura);
        if (resultado != Cuenta::MOVIMIENTO_OK) return resultado;

        referenciaPago = nuevaReferencia;
        saldoFinalCentavos = cuenta->saldoCentavos();
        return Cuenta::MOVIMIENTO_OK;
    }

    bool listarOperacionesPendientesFinanzas(const Usuario& actor) const {
        if (!puedeResolverOperacionesFinanzas(actor)) return false;
        if (operacionesPendientesFinanzas_.empty()) {
            cout << "No hay operaciones pendientes para Finanzas.\n";
            return true;
        }

        for (size_t i = 0; i < operacionesPendientesFinanzas_.size(); ++i) {
            const OperacionPendienteFinanzas& solicitud =
                operacionesPendientesFinanzas_[i];
            const Cliente* cliente = buscarCliente(solicitud.idCliente);
            cout << "\nSolicitud: " << solicitud.id
                 << " | Cliente: " << (cliente == nullptr
                    ? "No disponible" : cliente->nombre())
                 << " | ID: " << solicitud.idCliente
                 << " | Cuenta: " << solicitud.numeroCuenta
                 << " | Operacion: "
                 << (solicitud.deposito ? "Deposito" : "Retiro")
                 << " | Monto: ";
            imprimirMonto(solicitud.montoCentavos);
            cout << " | Cajero ID: " << solicitud.idCajero << '\n';
        }
        return true;
    }

    bool listarOperacionesEnviadasPorCajero(const Usuario& actor) const {
        const Trabajador* cajero = trabajadorActor(actor);
        if (cajero == nullptr || !esCajero(actor)) return false;
        bool haySolicitudes = false;
        for (size_t i = 0; i < operacionesPendientesFinanzas_.size(); ++i) {
            const OperacionPendienteFinanzas& solicitud =
                operacionesPendientesFinanzas_[i];
            if (solicitud.idCajero != cajero->id()) continue;
            haySolicitudes = true;
            cout << "\nSolicitud: " << solicitud.id
                 << " | ID cliente: " << solicitud.idCliente
                 << " | Cuenta: " << solicitud.numeroCuenta
                 << " | Operacion: "
                 << (solicitud.deposito ? "Deposito" : "Retiro")
                 << " | Monto: ";
            imprimirMonto(solicitud.montoCentavos);
            cout << " | Pendiente de Finanzas\n";
        }
        if (!haySolicitudes) {
            cout << "No tienes operaciones pendientes en Finanzas.\n";
        }
        return true;
    }

    Cuenta::ResultadoMovimiento resolverOperacionFinanzas(
        const Usuario& actor, const string& idSolicitud, bool aprobar,
        string& idCliente, string& nombreCliente, string& numeroCuenta,
        long long& montoCentavos, bool& deposito,
        long long& saldoFinalCentavos) {
        if (!puedeResolverOperacionesFinanzas(actor)) {
            return Cuenta::NO_AUTORIZADO;
        }

        for (vector<OperacionPendienteFinanzas>::iterator i =
                 operacionesPendientesFinanzas_.begin();
             i != operacionesPendientesFinanzas_.end(); ++i) {
            if (i->id != idSolicitud) continue;

            const OperacionPendienteFinanzas solicitud = *i;
            idCliente = solicitud.idCliente;
            numeroCuenta = solicitud.numeroCuenta;
            montoCentavos = solicitud.montoCentavos;
            deposito = solicitud.deposito;

            if (!aprobar) {
                operacionesPendientesFinanzas_.erase(i);
                return Cuenta::SOLICITUD_FINANZAS_RECHAZADA;
            }

            Cliente* cliente = buscarCliente(solicitud.idCliente);
            if (cliente == nullptr) return Cuenta::CUENTA_NO_ENCONTRADA;
            nombreCliente = cliente->nombre();
            const Cuenta::ResultadoMovimiento resultado =
                cliente->registrarMovimiento(
                    solicitud.numeroCuenta, solicitud.montoCentavos,
                    solicitud.deposito, saldoFinalCentavos);
            if (resultado == Cuenta::MOVIMIENTO_OK) {
                operacionesPendientesFinanzas_.erase(i);
            }
            return resultado;
        }
        return Cuenta::SOLICITUD_FINANZAS_NO_ENCONTRADA;
    }

    bool generarFactura(const Usuario& actor, const string& idCliente) const {
        if (!puedeOperarCaja(actor)) return false;
        const Cliente* cliente = buscarCliente(idCliente);
        if (cliente == nullptr) return false;

        cout << "\n========== FACTURA DEL CLIENTE ==========\n"
             << "Cliente: " << cliente->nombre() << '\n'
             << "ID: " << cliente->id() << '\n';
        for (size_t i = 0; i < cliente->cuentas().size(); ++i) {
            const Cuenta& cuenta = *cliente->cuentas()[i];
            cout << "\nCuenta: " << cuenta.numero()
                 << " (" << cuenta.tipo() << ") - "
                 << cuenta.estadoNombre() << "\nSaldo: ";
            imprimirMonto(cuenta.saldoCentavos());
            cout << " | Deuda de prestamo: ";
            imprimirMonto(cuenta.deudaPrestamoCentavos());
            cout << '\n';
            mostrarMovimientos(cuenta);
        }
        cout << "==========================================\n";
        return true;
    }

    const vector<Trabajador>& trabajadores() const { return trabajadores_; }

private:
    struct OperacionPendienteFinanzas {
        string id;
        string idCliente;
        string numeroCuenta;
        long long montoCentavos;
        bool deposito;
        string idCajero;
    };

    const Trabajador* trabajadorActor(const Usuario& actor) const {
        return dynamic_cast<const Trabajador*>(&actor);
    }

    Cliente* clienteAutenticado(const Usuario& actor) {
        const Cliente* clienteSesion = dynamic_cast<const Cliente*>(&actor);
        if (clienteSesion == nullptr) return nullptr;
        Cliente* clienteRegistrado = buscarCliente(clienteSesion->id());
        return clienteRegistrado == clienteSesion ? clienteRegistrado : nullptr;
    }

    bool tienePuesto(const Usuario& actor, const string& puesto) const {
        const Trabajador* trabajador = trabajadorActor(actor);
        return trabajador != nullptr && trabajador->puesto() == puesto;
    }

    bool esGerente(const Usuario& actor) const {
        return tienePuesto(actor, "Gerente");
    }

    bool esCajero(const Usuario& actor) const {
        return tienePuesto(actor, "Cajero");
    }

    bool puedeCrearCliente(const Usuario& actor) const {
        return esGerente(actor) || tienePuesto(actor, "Atencion al cliente");
    }

    bool puedeListarClientes(const Usuario& actor) const {
        return puedeCrearCliente(actor) ||
            tienePuesto(actor, "Asesor financiero");
    }

    bool puedeGestionarEstadoCuenta(const Usuario& actor) const {
        return esGerente(actor) || tienePuesto(actor, "Asesor financiero");
    }

    bool puedeOperarCaja(const Usuario& actor) const {
        return esGerente(actor) || tienePuesto(actor, "Cajero");
    }

    bool puedeResolverOperacionesFinanzas(const Usuario& actor) const {
        return esGerente(actor) || tienePuesto(actor, "Asesor financiero");
    }

    bool puedeRegistrarDeposito(const Usuario& actor) const {
        return puedeOperarCaja(actor) ||
            tienePuesto(actor, "Atencion al cliente") ||
            tienePuesto(actor, "Asesor financiero");
    }

    bool puedeRegistrarRetiro(const Usuario& actor) const {
        return puedeOperarCaja(actor) ||
            tienePuesto(actor, "Asesor financiero");
    }

    bool usuarioExiste(const string& usuario) const {
        if (administrador_.nombreUsuario() == usuario) {
            return true;
        }
        for (size_t i = 0; i < trabajadores_.size(); ++i) {
            if (trabajadores_[i].nombreUsuario() == usuario) {
                return true;
            }
        }
        for (size_t i = 0; i < clientes_.size(); ++i) {
            if (clientes_[i]->nombreUsuario() == usuario) {
                return true;
            }
        }
        return false;
    }

    bool idTrabajadorExiste(const string& id) const {
        for (size_t i = 0; i < trabajadores_.size(); ++i) {
            if (trabajadores_[i].id() == id) {
                return true;
            }
        }
        return false;
    }

    bool idClienteExiste(const string& id) const {
        for (size_t i = 0; i < clientes_.size(); ++i) {
            if (clientes_[i]->id() == id) {
                return true;
            }
        }
        return false;
    }

    Trabajador* buscarTrabajador(const string& id) {
        for (size_t i = 0; i < trabajadores_.size(); ++i) {
            if (trabajadores_[i].id() == id) {
                return &trabajadores_[i];
            }
        }
        return nullptr;
    }

    Cliente* buscarCliente(const string& id) {
        for (size_t i = 0; i < clientes_.size(); ++i) {
            if (clientes_[i]->id() == id) {
                return clientes_[i].get();
            }
        }
        return nullptr;
    }

    const Cliente* buscarCliente(const string& id) const {
        for (size_t i = 0; i < clientes_.size(); ++i) {
            if (clientes_[i]->id() == id) {
                return clientes_[i].get();
            }
        }
        return nullptr;
    }

    string nuevoNumeroCuenta(const string& prefijo) {
        return prefijo + to_string(siguienteCuenta_++);
    }

    string nuevaReferenciaTransferencia() {
        return "TR" + to_string(siguienteTransferencia_++);
    }

    Administrador administrador_;
    vector<Trabajador> trabajadores_;
    vector<unique_ptr<Cliente> > clientes_;
    unsigned long siguienteCuenta_;
    unsigned long siguienteOperacionFinanzas_;
    unsigned long siguienteTransferencia_;
    unsigned long siguientePago_;
    vector<OperacionPendienteFinanzas> operacionesPendientesFinanzas_;
};

void mostrarCuentas(const vector<unique_ptr<Cuenta> >& cuentas) {
    for (size_t i = 0; i < cuentas.size(); ++i) {
        cout << "  Cuenta " << cuentas[i]->numero()
             << " (" << cuentas[i]->tipo() << ") - "
             << cuentas[i]->estadoNombre() << " | Saldo: ";
        imprimirMonto(cuentas[i]->saldoCentavos());
        cout << " | Deuda de prestamo: ";
        imprimirMonto(cuentas[i]->deudaPrestamoCentavos());
        if (cuentas[i]->solicitudPrestamoCentavos() > 0) {
            cout << " | Prestamo pendiente de aprobacion: ";
            imprimirMonto(cuentas[i]->solicitudPrestamoCentavos());
        }
        cout << '\n';
    }
}

bool seleccionarPuesto(string& puesto) {
    string opcion;
    cout << "\nSeleccione el puesto:\n"
         << "1. Cajero\n"
         << "2. Atencion al cliente\n"
         << "3. Asesor financiero\n"
         << "4. Gerente\n"
         << "Opcion: ";
    getline(cin, opcion);

    if (opcion == "1") puesto = "Cajero";
    else if (opcion == "2") puesto = "Atencion al cliente";
    else if (opcion == "3") puesto = "Asesor financiero";
    else if (opcion == "4") puesto = "Gerente";
    else {
        cout << "Opcion de puesto no valida.\n";
        return false;
    }
    return true;
}

void crearTrabajador(SistemaBancario& sistema, const Usuario& admin) {
    string id, nombre, puesto, usuario, clave;
    if (!leerId("ID: ", id)) return;
    cout << "Nombre: "; getline(cin, nombre);
    if (!seleccionarPuesto(puesto)) return;
    cout << "Usuario de acceso: "; getline(cin, usuario);
    cout << "Contrasena: "; getline(cin, clave);
    cout << (sistema.crearTrabajador(admin, id, nombre, puesto, usuario, clave)
        ? "Trabajador creado.\n"
        : "No se pudo crear. Revise los datos, el ID y el usuario.\n");
}

void listarTrabajadores(const SistemaBancario& sistema) {
    const vector<Trabajador>& trabajadores = sistema.trabajadores();
    if (trabajadores.empty()) {
        cout << "No hay trabajadores registrados.\n";
        return;
    }

    size_t anchoId = 2, anchoNombre = 6, anchoPuesto = 6, anchoUsuario = 7;
    for (size_t i = 0; i < trabajadores.size(); ++i) {
        anchoId = max(anchoId, trabajadores[i].id().size());
        anchoNombre = max(anchoNombre, trabajadores[i].nombre().size());
        anchoPuesto = max(anchoPuesto, trabajadores[i].puesto().size());
        anchoUsuario = max(anchoUsuario, trabajadores[i].nombreUsuario().size());
    }

    cout << "\n" << left << setw(anchoId) << "ID" << " | "
         << setw(anchoNombre) << "Nombre" << " | "
         << setw(anchoPuesto) << "Puesto" << " | "
         << setw(anchoUsuario) << "Usuario" << '\n';
    for (size_t i = 0; i < trabajadores.size(); ++i) {
        cout << left << setw(anchoId) << trabajadores[i].id() << " | "
             << setw(anchoNombre) << trabajadores[i].nombre() << " | "
             << setw(anchoPuesto) << trabajadores[i].puesto() << " | "
             << setw(anchoUsuario) << trabajadores[i].nombreUsuario() << " | "
             << (trabajadores[i].estaActivo() ? "ACTIVO" : "INACTIVO") << '\n';
    }
}

void editarTrabajador(SistemaBancario& sistema, const Usuario& admin) {
    string id, nombre, puesto;
    if (!leerId("ID del trabajador: ", id)) return;
    cout << "Nuevo nombre: "; getline(cin, nombre);
    if (!seleccionarPuesto(puesto)) return;
    cout << (sistema.editarTrabajador(admin, id, nombre, puesto)
        ? "Trabajador actualizado.\n"
        : "No se encontro el trabajador o los datos no son validos.\n");
}

void eliminarTrabajador(SistemaBancario& sistema, const Usuario& admin) {
    string id, nombre;
    if (!leerId("ID del trabajador a eliminar: ", id)) return;
    if (sistema.eliminarTrabajador(admin, id, nombre)) {
        cout << "Trabajador " << nombre << " eliminado.\n";
    } else {
        cout << "No se encontro ese trabajador.\n";
    }
}

void cambiarEstadoTrabajador(SistemaBancario& sistema, const Usuario& admin,
                            bool desactivar) {
    string id, nombre;
    if (!leerId("ID del trabajador: ", id)) return;
    const bool actualizado = desactivar
        ? sistema.desactivarTrabajador(admin, id, nombre)
        : sistema.activarTrabajador(admin, id, nombre);
    if (!actualizado) {
        cout << "No se encontro el trabajador o ya tenia ese estado.\n";
        return;
    }
    cout << "Trabajador " << nombre
         << (desactivar ? " desactivado.\n" : " activado.\n");
}

void menuAdministrador(SistemaBancario& sistema, const Usuario& admin) {
    string opcion;
    while (true) {
        cout << "\n1. Crear trabajador\n2. Listar trabajadores\n"
             << "3. Editar trabajador\n4. Desactivar trabajador\n"
             << "5. Activar trabajador\n6. Eliminar trabajador\n"
             << "7. Cerrar sesion\n"
             << "Opcion: ";
        if (!getline(cin, opcion)) break;
        if (opcion == "1") crearTrabajador(sistema, admin);
        else if (opcion == "2") listarTrabajadores(sistema);
        else if (opcion == "3") editarTrabajador(sistema, admin);
        else if (opcion == "4") cambiarEstadoTrabajador(sistema, admin, true);
        else if (opcion == "5") cambiarEstadoTrabajador(sistema, admin, false);
        else if (opcion == "6") eliminarTrabajador(sistema, admin);
        else if (opcion == "7") break;
        else cout << "Opcion no valida.\n";
    }
}

void crearCliente(SistemaBancario& sistema, const Usuario& trabajador) {
    string id, nombre, usuario, clave, opcion, opcionCuenta, tipoCuenta;
    string textoDeposito, nombreCliente, numeroCuenta;
    long long montoInicialCentavos = 0, saldoFinalCentavos = 0;
    if (!leerId("ID del cliente: ", id)) return;
    cout << "Nombre completo: "; getline(cin, nombre);
    cout << "Usuario de acceso: "; getline(cin, usuario);
    cout << "Contrasena: "; getline(cin, clave);
    cout << "Producto (1: Ahorros, 2: Corriente, 3: Ambos): ";
    getline(cin, opcion);

    int producto = opcion == "1" ? 1 : opcion == "2" ? 2 : opcion == "3" ? 3 : 0;
    if (producto == 0) {
        cout << "Producto no valido; no se creo el cliente.\n";
        return;
    }

    cout << "Monto del deposito inicial (ejemplo 125.50): ";
    getline(cin, textoDeposito);
    if (!convertirMonto(textoDeposito, montoInicialCentavos)) {
        cout << "Monto no valido; no se creo el cliente.\n";
        return;
    }

    if (producto == 1) {
        tipoCuenta = "Ahorros";
    } else if (producto == 2) {
        tipoCuenta = "Corriente";
    } else {
        cout << "Cuenta para el deposito inicial (1: Ahorros, 2: Corriente): ";
        getline(cin, opcionCuenta);
        if (opcionCuenta == "1") tipoCuenta = "Ahorros";
        else if (opcionCuenta == "2") tipoCuenta = "Corriente";
        else {
            cout << "Opcion de cuenta no valida; no se creo el cliente.\n";
            return;
        }
    }

    if (!sistema.crearCliente(trabajador, id, nombre, usuario, clave, producto)) {
        cout << "No se pudo crear. Revise los datos, el ID y el usuario.\n";
        return;
    }
    const Cuenta::ResultadoMovimiento resultado =
        sistema.registrarDepositoApertura(
            trabajador, id, tipoCuenta, montoInicialCentavos,
            nombreCliente, numeroCuenta, saldoFinalCentavos);
    if (resultado != Cuenta::MOVIMIENTO_OK) {
        cout << "El cliente se creo, pero no se pudo registrar el deposito inicial.\n";
        return;
    }

    cout << "Cliente creado y deposito inicial registrado.\n";
    mostrarComprobante("Deposito inicial", id, nombreCliente, numeroCuenta,
                       montoInicialCentavos, saldoFinalCentavos);
}

void eliminarCuenta(SistemaBancario& sistema, const Usuario& trabajador) {
    string idCliente, numero, confirmacion, nombre, tipo;
    if (!leerId("ID del cliente: ", idCliente)) return;
    cout << "Numero de cuenta: "; getline(cin, numero);
    cout << "La cuenta se eliminara permanentemente.\n"
         << "Confirma eliminar la cuenta " << numero
         << " del cliente " << idCliente << "? (s/n): ";
    getline(cin, confirmacion);
    if (confirmacion != "s" && confirmacion != "S") {
        cout << "Eliminacion cancelada.\n";
        return;
    }

    if (sistema.eliminarCuenta(trabajador, idCliente, numero, nombre, tipo)) {
        cout << "Cuenta " << numero << " (" << tipo << ") del cliente "
             << nombre << " eliminada.\n";
    } else {
        cout << "No se encontro esa cuenta o tiene una solicitud/deuda pendiente.\n";
    }
}

void cambiarEstadoCuenta(SistemaBancario& sistema, const Usuario& trabajador,
                         bool suspender) {
    string idCliente, numero, confirmacion, nombre, tipo;
    if (!leerId("ID del cliente: ", idCliente)) return;
    cout << "Numero de cuenta: "; getline(cin, numero);
    const string accion = suspender ? "suspender" : "reactivar";
    cout << "Confirma " << accion << " la cuenta " << numero
         << " del cliente " << idCliente << "? (s/n): ";
    getline(cin, confirmacion);
    if (confirmacion != "s" && confirmacion != "S") {
        cout << "Operacion cancelada.\n";
        return;
    }

    const bool actualizado = suspender
        ? sistema.suspenderCuenta(trabajador, idCliente, numero, nombre, tipo)
        : sistema.reactivarCuenta(trabajador, idCliente, numero, nombre, tipo);
    if (actualizado) {
        cout << "Cuenta " << numero << " (" << tipo << ") del cliente "
             << nombre << (suspender ? " suspendida.\n" : " reactivada.\n");
    } else {
        cout << "No se encontro una cuenta que pueda "
             << accion << " para ese cliente.\n";
    }
}

void realizarMovimientoCuenta(SistemaBancario& sistema,
                              const Trabajador& trabajador, bool deposito) {
    string idCliente, numero, textoMonto, nombre, idSolicitudFinanzas;
    long long montoCentavos = 0, saldoFinalCentavos = 0;
    if (!leerId("ID del cliente: ", idCliente)) return;
    cout << "Numero de cuenta: "; getline(cin, numero);
    cout << "Monto (ejemplo 125.50): "; getline(cin, textoMonto);
    if (!convertirMonto(textoMonto, montoCentavos)) {
        cout << "Monto no valido. Ingrese un valor positivo con maximo dos decimales.\n";
        return;
    }

    const Cuenta::ResultadoMovimiento resultado = sistema.registrarMovimiento(
        trabajador, idCliente, numero, montoCentavos, deposito,
        nombre, saldoFinalCentavos, idSolicitudFinanzas);
    if (resultado == Cuenta::MOVIMIENTO_OK) {
        mostrarComprobante(deposito ? "Deposito" : "Retiro", idCliente, nombre,
                           numero, montoCentavos, saldoFinalCentavos);
    } else if (resultado == Cuenta::MOVIMIENTO_PENDIENTE_FINANZAS) {
        cout << "Operacion mayor a $4.000.000 enviada a Finanzas.\n"
             << "No se modifico el saldo. Numero de solicitud: "
             << idSolicitudFinanzas << '\n';
    } else if (resultado == Cuenta::CUENTA_NO_ENCONTRADA) {
        cout << "No se encontro esa cuenta para el cliente.\n";
    } else if (resultado == Cuenta::CUENTA_NO_ACTIVA) {
        cout << "La cuenta esta suspendida y no permite movimientos.\n";
    } else if (resultado == Cuenta::SALDO_INSUFICIENTE) {
        cout << "Saldo insuficiente para realizar el retiro.\n";
    } else if (resultado == Cuenta::SALDO_EXCEDE_LIMITE) {
        cout << "El monto supera el saldo maximo permitido.\n";
    } else {
        cout << "El puesto no tiene permiso para registrar movimientos.\n";
    }
}

void consultarMovimientosCaja(SistemaBancario& sistema,
                              const Trabajador& trabajador) {
    string idCliente, numero;
    if (!leerId("ID del cliente: ", idCliente)) return;
    cout << "Numero de cuenta: "; getline(cin, numero);
    if (!sistema.consultarMovimientos(trabajador, idCliente, numero)) {
        cout << "No se encontro esa cuenta o el puesto no tiene permiso.\n";
    }
}

void mostrarErrorTransferencia(Cuenta::ResultadoMovimiento resultado) {
    if (resultado == Cuenta::NO_AUTORIZADO) {
        cout << "No tienes permiso para realizar transferencias.\n";
    } else if (resultado == Cuenta::CUENTA_NO_ENCONTRADA) {
        cout << "No se encontro la cuenta de origen o destino.\n";
    } else if (resultado == Cuenta::CUENTA_NO_ACTIVA) {
        cout << "La cuenta esta suspendida y no permite transferencias.\n";
    } else if (resultado == Cuenta::SALDO_INSUFICIENTE) {
        cout << "Saldo insuficiente para realizar la transferencia.\n";
    } else if (resultado == Cuenta::MONTO_NO_VALIDO) {
        cout << "El monto debe ser positivo.\n";
    } else if (resultado == Cuenta::SALDO_EXCEDE_LIMITE) {
        cout << "La transferencia excede el saldo maximo de la cuenta destino.\n";
    } else if (resultado == Cuenta::CUENTA_ORIGEN_DESTINO_IGUAL) {
        cout << "La cuenta de origen y destino no pueden ser iguales.\n";
    } else if (resultado == Cuenta::DESTINATARIO_NO_ENCONTRADO) {
        cout << "No se encontro ese destinatario registrado.\n";
    } else if (resultado == Cuenta::DESTINATARIO_DUPLICADO) {
        cout << "Ya existe un destinatario con ese alias.\n";
    } else if (resultado == Cuenta::DESTINATARIO_INVALIDO) {
        cout << "Los datos del destinatario no son validos.\n";
    } else {
        cout << "No se pudo completar la transferencia.\n";
    }
}

void listarDestinatarios(const Cliente& cliente) {
    const vector<Destinatario>& destinatarios = cliente.destinatarios();
    if (destinatarios.empty()) {
        cout << "No tienes destinatarios registrados.\n";
        return;
    }

    cout << "\nDestinatarios registrados:\n";
    for (size_t i = 0; i < destinatarios.size(); ++i) {
        const Destinatario& destinatario = destinatarios[i];
        cout << "  Alias: " << destinatario.alias
             << " | Nombre: " << destinatario.nombre
             << " | Banco: " << destinatario.banco
             << " | Cuenta: " << destinatario.numeroCuenta
             << (destinatario.interbancario
                    ? " | Transferencia interbancaria simulada\n"
                    : " | Transferencia interna\n");
    }
}

void registrarDestinatario(SistemaBancario& sistema, const Cliente& cliente) {
    Destinatario destinatario = {};
    string opcion;
    cout << "Alias para identificar al destinatario: ";
    getline(cin, destinatario.alias);
    cout << "Tipo de destinatario:\n"
         << "1. Cliente de este banco\n"
         << "2. Cuenta de otro banco (simulada)\n"
         << "Seleccione: ";
    getline(cin, opcion);

    if (opcion == "1") {
        if (!leerId("ID del cliente destinatario: ", destinatario.idCliente)) {
            return;
        }
        cout << "Numero de cuenta destino: ";
        getline(cin, destinatario.numeroCuenta);
        destinatario.interbancario = false;
    } else if (opcion == "2") {
        cout << "Nombre del destinatario: ";
        getline(cin, destinatario.nombre);
        cout << "Banco destino: ";
        getline(cin, destinatario.banco);
        cout << "Numero de cuenta destino: ";
        getline(cin, destinatario.numeroCuenta);
        destinatario.interbancario = true;
    } else {
        cout << "Tipo de destinatario no valido.\n";
        return;
    }

    const Cuenta::ResultadoMovimiento resultado =
        sistema.registrarDestinatario(cliente, destinatario);
    if (resultado == Cuenta::MOVIMIENTO_OK) {
        cout << "Destinatario registrado.\n";
    } else {
        mostrarErrorTransferencia(resultado);
    }
}

void mostrarComprobanteTransferencia(
    const Cliente& cliente, const string& cuentaOrigen,
    const string& destino, const string& referencia, long long montoCentavos,
    long long saldoOrigenCentavos, bool interbancaria) {
    cout << "\n========== COMPROBANTE DE TRANSFERENCIA ==========\n"
         << "Cliente: " << cliente.nombre() << '\n'
         << "ID: " << cliente.id() << '\n'
         << "Origen: " << cuentaOrigen << '\n'
         << "Destino: " << destino << '\n'
         << "Monto: ";
    imprimirMonto(montoCentavos);
    cout << "\nSaldo de origen: ";
    imprimirMonto(saldoOrigenCentavos);
    cout << "\nReferencia: " << referencia
         << "\nEstado: "
         << (interbancaria ? "SIMULADA (sin conexion bancaria real)"
                           : "APLICADA")
         << "\n===================================================\n";
}

void transferirEntreCuentasPropias(
    SistemaBancario& sistema, const Cliente& cliente) {
    string cuentaOrigen, cuentaDestino, textoMonto, referencia;
    long long montoCentavos = 0, saldoOrigenCentavos = 0;
    long long saldoDestinoCentavos = 0;
    mostrarCuentas(cliente.cuentas());
    cout << "Numero de cuenta de origen: ";
    getline(cin, cuentaOrigen);
    cout << "Numero de cuenta destino: ";
    getline(cin, cuentaDestino);
    cout << "Monto (ejemplo 125.50): ";
    getline(cin, textoMonto);
    if (!convertirMonto(textoMonto, montoCentavos)) {
        cout << "Monto no valido. Ingrese un valor positivo con maximo dos decimales.\n";
        return;
    }

    const Cuenta::ResultadoMovimiento resultado =
        sistema.transferirEntreCuentasPropias(
            cliente, cuentaOrigen, cuentaDestino, montoCentavos, referencia,
            saldoOrigenCentavos, saldoDestinoCentavos);
    if (resultado != Cuenta::MOVIMIENTO_OK) {
        mostrarErrorTransferencia(resultado);
        return;
    }

    mostrarComprobanteTransferencia(
        cliente, cuentaOrigen, "Cuenta propia " + cuentaDestino, referencia,
        montoCentavos, saldoOrigenCentavos, false);
    cout << "Saldo de la cuenta destino: ";
    imprimirMonto(saldoDestinoCentavos);
    cout << '\n';
}

void transferirADestinatario(
    SistemaBancario& sistema, const Cliente& cliente) {
    string cuentaOrigen, alias, textoMonto, referencia;
    long long montoCentavos = 0, saldoOrigenCentavos = 0;
    listarDestinatarios(cliente);
    if (cliente.destinatarios().empty()) return;

    cout << "Numero de cuenta de origen: ";
    getline(cin, cuentaOrigen);
    cout << "Alias del destinatario: ";
    getline(cin, alias);
    cout << "Monto (ejemplo 125.50): ";
    getline(cin, textoMonto);
    if (!convertirMonto(textoMonto, montoCentavos)) {
        cout << "Monto no valido. Ingrese un valor positivo con maximo dos decimales.\n";
        return;
    }

    const Destinatario* destinatario = cliente.buscarDestinatario(alias);
    const Cuenta::ResultadoMovimiento resultado =
        sistema.transferirADestinatario(
            cliente, cuentaOrigen, alias, montoCentavos, referencia,
            saldoOrigenCentavos);
    if (resultado != Cuenta::MOVIMIENTO_OK) {
        mostrarErrorTransferencia(resultado);
        return;
    }

    const string detalleDestino = destinatario->nombre + " | " +
        destinatario->banco + " | Cuenta " + destinatario->numeroCuenta;
    mostrarComprobanteTransferencia(
        cliente, cuentaOrigen, detalleDestino, referencia, montoCentavos,
        saldoOrigenCentavos, destinatario->interbancario);
}

void menuTransferencias(SistemaBancario& sistema, const Cliente& cliente) {
    string opcion;
    while (true) {
        cout << "\n1. Transferir entre mis cuentas\n"
             << "2. Transferir a un destinatario registrado\n"
             << "3. Volver\nSeleccione: ";
        if (!getline(cin, opcion)) break;
        if (opcion == "1") {
            transferirEntreCuentasPropias(sistema, cliente);
        } else if (opcion == "2") {
            transferirADestinatario(sistema, cliente);
        } else if (opcion == "3") {
            break;
        } else {
            cout << "Opcion no valida.\n";
        }
    }
}

void realizarPagoServicio(SistemaBancario& sistema, const Cliente& cliente) {
    static const char* const servicios[] = {
        "Energia", "Agua", "Gas", "Internet", "Telefonia"
    };
    const size_t cantidadServicios = sizeof(servicios) / sizeof(servicios[0]);
    string opcion, numeroCuenta, referenciaFactura, textoMonto;
    long long montoCentavos = 0, saldoFinalCentavos = 0;
    string referenciaPago;

    cout << "\nPago local simulado; no se conecta con empresas externas.\n"
         << "Servicio:\n";
    for (size_t i = 0; i < cantidadServicios; ++i) {
        cout << i + 1 << ". " << servicios[i] << '\n';
    }
    cout << "Seleccione: ";
    if (!getline(cin, opcion)) return;
    if (opcion.size() != 1 || opcion[0] < '1' ||
        static_cast<size_t>(opcion[0] - '1') >= cantidadServicios) {
        cout << "Servicio no valido.\n";
        return;
    }
    const string servicio = servicios[opcion[0] - '1'];

    mostrarCuentas(cliente.cuentas());
    cout << "Numero de cuenta para pagar: ";
    if (!getline(cin, numeroCuenta)) return;
    cout << "Numero de factura o referencia: ";
    if (!getline(cin, referenciaFactura)) return;
    if (referenciaFactura.find_first_not_of(" \t\r\n") == string::npos) {
        cout << "La referencia de la factura no puede estar vacia.\n";
        return;
    }
    cout << "Monto (ejemplo 125.50): ";
    if (!getline(cin, textoMonto)) return;
    if (!convertirMonto(textoMonto, montoCentavos)) {
        cout << "Monto no valido. Ingrese un valor positivo con maximo dos decimales.\n";
        return;
    }

    const Cuenta::ResultadoMovimiento resultado =
        sistema.registrarPagoServicio(
            cliente, numeroCuenta, servicio, referenciaFactura,
            montoCentavos, referenciaPago, saldoFinalCentavos);
    if (resultado != Cuenta::MOVIMIENTO_OK) {
        if (resultado == Cuenta::NO_AUTORIZADO) {
            cout << "No tienes permiso para realizar este pago.\n";
        } else if (resultado == Cuenta::CUENTA_NO_ENCONTRADA) {
            cout << "No se encontro esa cuenta.\n";
        } else if (resultado == Cuenta::CUENTA_NO_ACTIVA) {
            cout << "La cuenta esta suspendida y no permite pagos.\n";
        } else if (resultado == Cuenta::SALDO_INSUFICIENTE) {
            cout << "Saldo insuficiente para realizar el pago.\n";
        } else if (resultado == Cuenta::MONTO_NO_VALIDO) {
            cout << "El monto del pago debe ser positivo.\n";
        } else if (resultado == Cuenta::PAGO_DATOS_INVALIDOS) {
            cout << "El servicio y la referencia de factura son obligatorios.\n";
        } else {
            cout << "No se pudo registrar el pago.\n";
        }
        return;
    }

    cout << "\n========== COMPROBANTE DE PAGO ==========\n"
         << "Servicio: " << servicio << '\n'
         << "Factura/referencia: " << referenciaFactura << '\n'
         << "Cuenta: " << numeroCuenta << "\nMonto: ";
    imprimirMonto(montoCentavos);
    cout << "\nSaldo actual: ";
    imprimirMonto(saldoFinalCentavos);
    cout << "\nReferencia bancaria: " << referenciaPago
         << "\nEstado: SIMULADO EN EL SISTEMA LOCAL\n"
         << "No se realizo un pago real a la empresa de servicios.\n"
         << "=========================================\n";
}

void generarFacturaPorId(SistemaBancario& sistema,
                         const Trabajador& trabajador) {
    string idCliente;
    if (!leerId("ID del cliente para generar la factura: ", idCliente)) return;
    if (!sistema.generarFactura(trabajador, idCliente)) {
        cout << "No se encontro un cliente con ese ID o el puesto no tiene permiso.\n";
    }
}

void verOperacionesPendientesFinanzas(SistemaBancario& sistema,
                                      const Trabajador& trabajador) {
    if (!sistema.listarOperacionesPendientesFinanzas(trabajador)) {
        cout << "Tu puesto no tiene permiso para ver estas solicitudes.\n";
    }
}

void verOperacionesEnviadasPorCajero(SistemaBancario& sistema,
                                     const Trabajador& cajero) {
    if (!sistema.listarOperacionesEnviadasPorCajero(cajero)) {
        cout << "No se pudieron consultar tus operaciones pendientes.\n";
    }
}

void resolverOperacionPendienteFinanzas(SistemaBancario& sistema,
                                        const Trabajador& financiero) {
    string idSolicitud, decision, idCliente, nombreCliente, numeroCuenta;
    long long montoCentavos = 0, saldoFinalCentavos = 0;
    bool deposito = false;
    if (!leerId("Numero de solicitud: ", idSolicitud)) return;
    cout << "Aprobar o rechazar (a/r): "; getline(cin, decision);
    if (decision != "a" && decision != "A" &&
        decision != "r" && decision != "R") {
        cout << "Decision no valida.\n";
        return;
    }

    const bool aprobar = decision == "a" || decision == "A";
    const Cuenta::ResultadoMovimiento resultado =
        sistema.resolverOperacionFinanzas(
            financiero, idSolicitud, aprobar, idCliente, nombreCliente,
            numeroCuenta, montoCentavos, deposito, saldoFinalCentavos);
    if (resultado == Cuenta::MOVIMIENTO_OK) {
        mostrarComprobante(deposito ? "Deposito aprobado por Finanzas"
                                    : "Retiro aprobado por Finanzas",
                           idCliente, nombreCliente, numeroCuenta,
                           montoCentavos, saldoFinalCentavos);
    } else if (resultado == Cuenta::SOLICITUD_FINANZAS_RECHAZADA) {
        cout << "Operacion rechazada por Finanzas; no se modifico el saldo.\n";
    } else if (resultado == Cuenta::SOLICITUD_FINANZAS_NO_ENCONTRADA) {
        cout << "No se encontro esa solicitud pendiente.\n";
    } else if (resultado == Cuenta::CUENTA_NO_ENCONTRADA) {
        cout << "No se encontro la cuenta asociada a la solicitud.\n";
    } else if (resultado == Cuenta::CUENTA_NO_ACTIVA) {
        cout << "La cuenta esta suspendida; la solicitud sigue pendiente.\n";
    } else if (resultado == Cuenta::SALDO_INSUFICIENTE) {
        cout << "Saldo insuficiente; la solicitud sigue pendiente.\n";
    } else if (resultado == Cuenta::SALDO_EXCEDE_LIMITE) {
        cout << "No se puede aprobar porque excede el saldo maximo.\n";
    } else {
        cout << "No se pudo resolver la solicitud.\n";
    }
}

void registrarPagoPrestamo(SistemaBancario& sistema,
                           const Trabajador& cajero) {
    string idCliente, numero, textoMonto, nombre;
    long long montoCentavos = 0, saldoFinalCentavos = 0;
    long long deudaPrestamoCentavos = 0;
    if (!leerId("ID del cliente: ", idCliente)) return;
    cout << "Numero de cuenta corriente: "; getline(cin, numero);
    cout << "Monto del pago (ejemplo 125.50): "; getline(cin, textoMonto);
    if (!convertirMonto(textoMonto, montoCentavos)) {
        cout << "Monto no valido. Ingrese un valor positivo con maximo dos decimales.\n";
        return;
    }

    const Cuenta::ResultadoPrestamo resultado = sistema.registrarPagoPrestamo(
        cajero, idCliente, numero, montoCentavos, nombre,
        saldoFinalCentavos, deudaPrestamoCentavos);
    if (resultado == Cuenta::PAGO_PRESTAMO_OK) {
        mostrarComprobante("Pago de prestamo", idCliente, nombre, numero,
                           montoCentavos, saldoFinalCentavos);
        cout << "Deuda restante: ";
        imprimirMonto(deudaPrestamoCentavos);
        cout << '\n';
    } else if (resultado == Cuenta::PRESTAMO_CUENTA_NO_ENCONTRADA) {
        cout << "No se encontro esa cuenta corriente para el cliente.\n";
    } else if (resultado == Cuenta::TIPO_NO_ADMITE_PRESTAMO) {
        cout << "Los prestamos solo se manejan en cuentas corrientes.\n";
    } else if (resultado == Cuenta::PRESTAMO_CUENTA_NO_ACTIVA) {
        cout << "La cuenta esta suspendida y no permite pagos.\n";
    } else if (resultado == Cuenta::DEUDA_NO_ENCONTRADA) {
        cout << "La cuenta no tiene una deuda de prestamo pendiente.\n";
    } else if (resultado == Cuenta::SALDO_INSUFICIENTE_PAGO) {
        cout << "Saldo insuficiente para pagar el prestamo.\n";
    } else if (resultado == Cuenta::PAGO_SUPERA_DEUDA) {
        cout << "El pago supera la deuda pendiente.\n";
    } else {
        cout << "El puesto no tiene permiso para registrar pagos.\n";
    }
}

void solicitarPrestamo(SistemaBancario& sistema, const Cliente& cliente) {
    string numero, textoMonto;
    long long montoCentavos = 0;
    cout << "Numero de cuenta corriente: "; getline(cin, numero);
    cout << "Monto solicitado (ejemplo 125.50): ";
    getline(cin, textoMonto);
    if (!convertirMonto(textoMonto, montoCentavos)) {
        cout << "Monto no valido. Ingrese un valor positivo con maximo dos decimales.\n";
        return;
    }

    const Cuenta::ResultadoPrestamo resultado =
        sistema.solicitarPrestamo(cliente, numero, montoCentavos);
    if (resultado == Cuenta::PRESTAMO_SOLICITADO) {
        cout << "Solicitud enviada al gerente para aprobacion.\n";
    } else if (resultado == Cuenta::PRESTAMO_CUENTA_NO_ENCONTRADA) {
        cout << "No se encontro esa cuenta.\n";
    } else if (resultado == Cuenta::TIPO_NO_ADMITE_PRESTAMO) {
        cout << "Solo las cuentas corrientes pueden solicitar prestamos.\n";
    } else if (resultado == Cuenta::PRESTAMO_CUENTA_NO_ACTIVA) {
        cout << "La cuenta esta suspendida y no puede solicitar prestamos.\n";
    } else if (resultado == Cuenta::SOLICITUD_YA_EXISTE) {
        cout << "La cuenta ya tiene una solicitud pendiente.\n";
    } else if (resultado == Cuenta::DEUDA_PRESTAMO_PENDIENTE) {
        cout << "Debe pagar el prestamo actual antes de solicitar otro.\n";
    } else {
        cout << "No se pudo procesar la solicitud.\n";
    }
}

void consultarMovimientosCliente(const Cliente& cliente) {
    string numeroCuenta, opcion, referencia;
    mostrarCuentas(cliente.cuentas());
    cout << "Numero de cuenta para consultar: ";
    getline(cin, numeroCuenta);
    const Cuenta* cuenta = cliente.buscarCuenta(numeroCuenta);
    if (cuenta == nullptr) {
        cout << "No se encontro esa cuenta entre tus productos.\n";
        return;
    }

    FiltroMovimientos filtro;
    if (!capturarFiltroMovimientos(filtro)) return;
    const vector<Cuenta::Movimiento> movimientos =
        filtrarMovimientos(*cuenta, filtro);
    cout << "\nMovimientos de " << cuenta->numero()
         << " que coinciden: " << movimientos.size() << '\n';
    mostrarListaMovimientos(movimientos);

    cout << "Consultar detalle de un movimiento por referencia? (s/n): ";
    getline(cin, opcion);
    if (opcion == "s" || opcion == "S") {
        cout << "Referencia: ";
        getline(cin, referencia);
        bool encontrado = false;
        for (size_t i = 0; i < movimientos.size(); ++i) {
            if (movimientos[i].referencia == referencia) {
                imprimirDetalleMovimiento(movimientos[i]);
                encontrado = true;
                break;
            }
        }
        if (!encontrado) {
            cout << "No se encontro esa referencia entre los resultados.\n";
        }
    }

    cout << "Exportar estos resultados a CSV? (s/n): ";
    getline(cin, opcion);
    if (opcion != "s" && opcion != "S") return;

    string selloTiempo = fechaHoraActual();
    for (size_t i = 0; i < selloTiempo.size(); ++i) {
        if (!isalnum(static_cast<unsigned char>(selloTiempo[i]))) {
            selloTiempo[i] = '_';
        }
    }
    const string ruta = "extracto_" + cuenta->numero() + "_" +
        selloTiempo + ".csv";
    if (exportarMovimientosCsv(*cuenta, filtro, ruta)) {
        cout << "Extracto CSV creado en la carpeta de ejecucion: "
             << ruta << '\n';
    } else {
        cout << "No se pudo crear el archivo CSV: " << ruta << '\n';
    }
}

void resolverSolicitudPrestamo(SistemaBancario& sistema,
                               const Trabajador& gerente) {
    string idCliente, numero, decision, nombre;
    long long saldoFinalCentavos = 0, deudaPrestamoCentavos = 0;
    if (!leerId("ID del cliente: ", idCliente)) return;
    cout << "Numero de cuenta corriente: "; getline(cin, numero);
    cout << "Aprobar o rechazar (a/r): "; getline(cin, decision);
    if (decision != "a" && decision != "A" &&
        decision != "r" && decision != "R") {
        cout << "Decision no valida.\n";
        return;
    }

    const bool aprobar = decision == "a" || decision == "A";
    const Cuenta::ResultadoPrestamo resultado =
        sistema.resolverSolicitudPrestamo(
            gerente, idCliente, numero, aprobar, nombre,
            saldoFinalCentavos, deudaPrestamoCentavos);
    if (resultado == Cuenta::PRESTAMO_APROBADO) {
        cout << "Prestamo aprobado para " << nombre << ". Saldo: ";
        imprimirMonto(saldoFinalCentavos);
        cout << " | Deuda: ";
        imprimirMonto(deudaPrestamoCentavos);
        cout << '\n';
    } else if (resultado == Cuenta::PRESTAMO_RECHAZADO) {
        cout << "Solicitud de prestamo rechazada.\n";
    } else if (resultado == Cuenta::PRESTAMO_CUENTA_NO_ENCONTRADA) {
        cout << "No se encontro esa cuenta para el cliente.\n";
    } else if (resultado == Cuenta::SOLICITUD_NO_ENCONTRADA) {
        cout << "La cuenta no tiene una solicitud pendiente.\n";
    } else if (resultado == Cuenta::PRESTAMO_CUENTA_NO_ACTIVA) {
        cout << "La cuenta esta suspendida y no se puede aprobar el prestamo.\n";
    } else {
        cout << "El puesto no tiene permiso para resolver prestamos.\n";
    }
}

void menuCajero(SistemaBancario& sistema, const Trabajador& cajero) {
    string opcion;
    while (true) {
        cout << "\nPuesto: Cajero\n"
             << "1. Registrar deposito\n"
             << "2. Registrar retiro\n"
             << "3. Registrar pago de prestamo\n"
             << "4. Consultar movimientos\n"
             << "5. Cerrar sesion\nOpcion: ";
        if (!getline(cin, opcion)) break;
        if (opcion == "1") realizarMovimientoCuenta(sistema, cajero, true);
        else if (opcion == "2") realizarMovimientoCuenta(sistema, cajero, false);
        else if (opcion == "3") registrarPagoPrestamo(sistema, cajero);
        else if (opcion == "4") consultarMovimientosCaja(sistema, cajero);
        else if (opcion == "5") break;
        else cout << "Opcion no valida.\n";
    }
}

void menuAtencionCliente(SistemaBancario& sistema,
                         const Trabajador& trabajador) {
    string opcion;
    while (true) {
        cout << "\nPuesto: Atencion al cliente\n"
             << "1. Crear cliente y asociar producto\n"
             << "2. Listar clientes y cuentas\n"
             << "3. Registrar deposito\n"
             << "4. Cerrar sesion\nOpcion: ";
        if (!getline(cin, opcion)) break;
        if (opcion == "1") crearCliente(sistema, trabajador);
        else if (opcion == "2") sistema.listarClientes(trabajador);
        else if (opcion == "3") realizarMovimientoCuenta(sistema, trabajador, true);
        else if (opcion == "4") break;
        else cout << "Opcion no valida.\n";
    }
}

void elegirMovimientoFinanciero(SistemaBancario& sistema,
                                const Trabajador& asesor) {
    string opcion;
    cout << "1. Depositar\n2. Retirar\nSeleccione la operacion: ";
    getline(cin, opcion);
    if (opcion == "1") {
        realizarMovimientoCuenta(sistema, asesor, true);
    } else if (opcion == "2") {
        realizarMovimientoCuenta(sistema, asesor, false);
    } else {
        cout << "Opcion de movimiento no valida.\n";
    }
}

void menuAsesorFinanciero(SistemaBancario& sistema,
                          const Trabajador& asesor) {
    string opcion;
    while (true) {
        cout << "\nPuesto: Asesor financiero\n"
             << "1. Consultar estado de clientes y cuentas\n"
             << "2. Suspender cuenta\n"
             << "3. Reactivar cuenta\n"
             << "4. Registrar deposito o retiro\n"
             << "5. Cerrar sesion\nOpcion: ";
        if (!getline(cin, opcion)) break;
        if (opcion == "1") sistema.listarClientes(asesor);
        else if (opcion == "2") cambiarEstadoCuenta(sistema, asesor, true);
        else if (opcion == "3") cambiarEstadoCuenta(sistema, asesor, false);
        else if (opcion == "4") elegirMovimientoFinanciero(sistema, asesor);
        else if (opcion == "5") break;
        else cout << "Opcion no valida.\n";
    }
}

void menuGerente(SistemaBancario& sistema, const Trabajador& gerente) {
    string opcion;
    while (true) {
        cout << "\nPuesto: Gerente\n"
             << "1. Crear cliente y asociar producto\n"
             << "2. Listar clientes y cuentas\n"
             << "3. Registrar deposito\n"
             << "4. Registrar retiro\n"
             << "5. Consultar movimientos\n"
             << "6. Suspender cuenta\n"
             << "7. Reactivar cuenta\n"
             << "8. Eliminar cuenta\n"
             << "9. Ver solicitudes de prestamo\n"
             << "10. Resolver solicitud de prestamo\n"
             << "11. Cerrar sesion\nOpcion: ";
        if (!getline(cin, opcion)) break;
        if (opcion == "1") crearCliente(sistema, gerente);
        else if (opcion == "2") sistema.listarClientes(gerente);
        else if (opcion == "3") realizarMovimientoCuenta(sistema, gerente, true);
        else if (opcion == "4") realizarMovimientoCuenta(sistema, gerente, false);
        else if (opcion == "5") consultarMovimientosCaja(sistema, gerente);
        else if (opcion == "6") cambiarEstadoCuenta(sistema, gerente, true);
        else if (opcion == "7") cambiarEstadoCuenta(sistema, gerente, false);
        else if (opcion == "8") eliminarCuenta(sistema, gerente);
        else if (opcion == "9") sistema.listarSolicitudesPrestamo(gerente);
        else if (opcion == "10") resolverSolicitudPrestamo(sistema, gerente);
        else if (opcion == "11") break;
        else cout << "Opcion no valida.\n";
    }
}

void menuTrabajador(SistemaBancario& sistema, const Trabajador& trabajador) {
    if (trabajador.puesto() == "Cajero") {
        menuCajero(sistema, trabajador);
    } else if (trabajador.puesto() == "Atencion al cliente") {
        menuAtencionCliente(sistema, trabajador);
    } else if (trabajador.puesto() == "Asesor financiero") {
        menuAsesorFinanciero(sistema, trabajador);
    } else if (trabajador.puesto() == "Gerente") {
        menuGerente(sistema, trabajador);
    } else {
        cout << "El puesto del trabajador no tiene un menu asignado.\n";
    }
}

void menuCliente(SistemaBancario& sistema, const Cliente& cliente) {
    string opcion;
    while (true) {
        cout << "\n1. Consultar mis cuentas y saldos\n"
             << "2. Consultar mis movimientos\n"
             << "3. Registrar destinatario\n"
             << "4. Ver destinatarios\n"
             << "5. Hacer transferencia\n"
             << "6. Pagar servicio\n"
             << "7. Solicitar prestamo\n"
             << "8. Cerrar sesion\nOpcion: ";
        if (!getline(cin, opcion)) break;
        if (opcion == "1") {
            mostrarCuentas(cliente.cuentas());
        } else if (opcion == "2") {
            consultarMovimientosCliente(cliente);
        } else if (opcion == "3") {
            registrarDestinatario(sistema, cliente);
        } else if (opcion == "4") {
            listarDestinatarios(cliente);
        } else if (opcion == "5") {
            menuTransferencias(sistema, cliente);
        } else if (opcion == "6") {
            realizarPagoServicio(sistema, cliente);
        } else if (opcion == "7") {
            solicitarPrestamo(sistema, cliente);
        } else if (opcion == "8") {
            break;
        } else {
            cout << "Opcion no valida.\n";
        }
    }
}

int main() {
    SistemaBancario sistema;
    string opcion;
    while (true) {
        cout << "        SISTEMA BANCARIO\n"
             
             << "1. Acceso Administrador/Trabajador\n"
             << "2. Iniciar sesion Cliente\n"
             << "3. Salir\nOpcion: ";
        if (!getline(cin, opcion)) break;
        if (opcion == "3") break;
        if (opcion != "1" && opcion != "2") {
            cout << "Opcion no valida.\n";
            continue;
        }

        string usuario, clave;
        cout << "Usuario: "; getline(cin, usuario);
        cout << "Contrasena: "; getline(cin, clave);
        const Usuario* activo = sistema.iniciarSesion(usuario, clave);
        if (activo == nullptr ||
            (opcion == "1" && activo->esCliente()) ||
            (opcion == "2" && !activo->esCliente())) {
            cout << "Credenciales incorrectas o no corresponden a este tipo de acceso.\n";
        } else if (activo->esAdministrador()) {
            cout << "Bienvenido, administrador.\n";
            menuAdministrador(sistema, *activo);
        } else if (activo->esTrabajador()) {
            cout << "Bienvenido, trabajador.\n";
            const Trabajador* trabajador =
                dynamic_cast<const Trabajador*>(activo);
            if (trabajador != nullptr) menuTrabajador(sistema, *trabajador);
        } else if (activo->esCliente()) {
            const Cliente* cliente = dynamic_cast<const Cliente*>(activo);
            cout << "Bienvenido, cliente.\n";
            if (cliente != nullptr) menuCliente(sistema, *cliente);
        }
    }
    return 0;
}
