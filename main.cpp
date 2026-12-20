
// The Legend of June  -  Etapa 2 (solo C++)
// Arquitectura de Computadores, TEC, II Semestre 2026
//
// Andres Rodriguez Orozco   - 2026087874
// Sebastian Marin Mora      - 2026009715
// Julian Solorzano Hernandez - 2026086615
// Abril Gonzalez Morales    - 2024207854

#include <cstdint>
#include <vector>
#include <functional>
#include <string>
#include <csignal>
#include <ctime>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <clocale>
#include <ncurses.h>
#include <algorithm>
#include <cstdio>
#include <unistd.h>
#include "audio.h"


// CONSTANTES DEL JUEGO
// Pantalla: el juego necesita una terminal de al menos 80x24 (PANT_W x PANT_H).
// La arena (90x30 celdas) es mas grande que la pantalla: se ve a traves de una
// camara de VISTA_W x VISTA_H celdas que sigue al jugador y queda dentro de los
// bordes del mapa. La vista empieza en (ARENA_X, ARENA_Y); las filas de arriba y
// de abajo quedan libres para el HUD.
// FP_BITS: posiciones y velocidades son enteros de 32 bits en punto fijo con
// 8 bits fraccionarios (256 = 1 celda). No se usa punto flotante.
// MAX_ENT: tope de enemigos, de proyectiles y de corazones (arreglos fijos).
// NS_CUADRO: 33.3 ms por cuadro = 30 cuadros por segundo.
const int ARENA_W = 90;
const int ARENA_H = 30;
const int PANT_W = 80;
const int PANT_H = 24;
const int ARENA_X = 0;
const int ARENA_Y = 3;
const int VISTA_W = 80;
const int VISTA_H = 19;
const int FP_BITS = 8;
const int MAX_ENT = 64;
const int NUM_MAPAS = 15;
const long NS_CUADRO = 33333333L;
// Password y modo debug: tope de caracteres y tope de seguridad para oleadas
// enormes (evita desbordes en los calculos de 64 bits).
const int MAX_PASSWORD = 24;
const int MAX_BUFFER_TECLAS = 64;
const long long WAVE_MAX = 1000000000000LL;

// Valores de combate (en cuadros salvo que se diga otra cosa):
//  - VIDA_JUGADOR / INMUNE_JUGADOR: vida inicial y cuadros de invulnerabilidad tras un golpe.
//  - GOLPE_DURACION / GOLPE_ESPERA: cuanto dura la zona de golpe y la espera para volver a atacar.
//  - PARPADEO_CUADROS / INMUNE_ENEMIGO: parpadeo e inmunidad corta del enemigo herido.
//  - MANTENER_TECLA: cuadros que se sigue moviendo el jugador tras soltar una tecla
//    (la terminal no avisa cuando se suelta, solo repite la tecla).
//  - ATURDIR_CUADROS / EMPUJE_CELDAS: aturdimiento y empuje del enemigo que toca al jugador.
//  - DESVIO_CUADROS: cuadros que un enemigo trabado rodea un obstaculo.
// Balance global: vida maxima del jugador = vida base original x 2.5 (+150%).
// Se calcula una sola vez; las mejoras (M_NUCLEO) parten de este valor y suman
// solo su propio incremento, sin volver a aplicar el multiplicador.
const int VIDA_JUGADOR_BASE = 10;
const int VIDA_JUGADOR_MULT_PCT = 250;
const int VIDA_JUGADOR = VIDA_JUGADOR_BASE * VIDA_JUGADOR_MULT_PCT / 100;
const int INMUNE_JUGADOR = 30;
const int GOLPE_DURACION = 4;
const int GOLPE_ESPERA = 10;
const int PARPADEO_CUADROS = 6;
const int INMUNE_ENEMIGO = 8;
const int MANTENER_TECLA = 4;
const int ATURDIR_CUADROS = 35;
const int EMPUJE_CELDAS = 4;
const int TECLA_ESC = 27;
const int DESVIO_CUADROS = 45;
// Corazones: probabilidad (%) de que un enemigo muerto suelte uno, cuadros que
// dura en el suelo y cuadros finales en los que parpadea.
const int PROB_CORAZON = 25;      // % de probabilidad de que un enemigo suelte un corazon
const int PROB_CORAZON_JEFE = 20; // % de probabilidad de que el jefe suelte un corazon al ser golpeado
const int VIDA_CORAZON = 450;     // cuadros que dura un corazon en el suelo (15 s)
const int CORAZON_PARPADEA = 90;  // en los ultimos cuadros el corazon parpadea
// Mejoras: la tienda aparece cada RONDAS_POR_TIENDA rondas completadas y el escudo
// de emergencia se recarga en ESCUDO_RECARGA cuadros.
const int RONDAS_POR_TIENDA = 3;
const int ESCUDO_RECARGA = 300;

// PROGRESION INFINITA Y JEFES
// La partida no tiene final por oleadas: el contador sube sin limite. Cada hito
// de HITOS_JEFE lanza un jefe distinto (el ultimo requiere haber vencido a todos
// los anteriores). Despues del ultimo hito las oleadas normales continuan.
const int NUM_JEFES = 6;
const int HITOS_JEFE[NUM_JEFES] = { 5, 10, 15, 20, 25, 30 };

// Encuentro de jefes configurado desde el menu debug.
enum EncuentroDebug { ENC_NORMAL, ENC_SELECCION, ENC_ALEATORIO, ENC_ALEATORIO_MULTI };

// MODOS DE JUEGO
// Historia: recorrido fijo de 6 jefes con final despues del ultimo.
// Purgatorio: supervivencia sin fin; los jefes se repiten y la dificultad sube.
enum ModoJuego { MODO_HISTORIA, MODO_PURGATORIO };

// Purgatorio: un jefe aparece cada HITO_JEFE_PURGATORIO oleadas, elegido al azar
// entre los 5 jefes normales (el jefe final solo existe en Historia).
const int HITO_JEFE_PURGATORIO = 5;
const int POOL_JEFES_PURGATORIO = 5;

// JEFES SIMULTANEOS
// Parametros faciles de ajustar: cuantos jefes pueden salir a la vez y con que
// probabilidad aparecen acompanantes en un encuentro.
const int MAX_JEFES_SIMULTANEOS = 3;
const int MAX_BARRAS_JEFE = MAX_JEFES_SIMULTANEOS;
// Historia: solo hay acompanantes desde la oleada 10 y 20, y nunca con el jefe
// final. Los acompanantes son jefes ya vencidos (no se saltan hitos).
const int HIST_PROB_DOBLE = 35;          // % por encuentro desde HIST_OLEADA_DOBLE_MIN
const int HIST_PROB_TRIPLE = 15;         // % por encuentro desde HIST_OLEADA_TRIPLE_MIN
const int HIST_OLEADA_DOBLE_MIN = 10;
const int HIST_OLEADA_TRIPLE_MIN = 20;
// Purgatorio: la probabilidad de doble/triple jefe sube con la oleada.
const int PURG_PROB_DOBLE_BASE = 20;     // % en el primer jefe
const int PURG_PROB_DOBLE_INC = 1;       // +% por oleada
const int PURG_PROB_DOBLE_MAX = 70;
const int PURG_OLEADA_TRIPLE = 20;       // recien desde esta oleada puede salir triple
const int PURG_PROB_TRIPLE_BASE = 10;    // % base al llegar a PURG_OLEADA_TRIPLE
const int PURG_PROB_TRIPLE_INC = 1;      // +% por oleada encima del umbral
const int PURG_PROB_TRIPLE_MAX = 40;
// Purgatorio: vida de los jefes = 100% + 2% por oleada (tope 300%).
const int PURG_VIDA_JEFE_BASE = 100;
const int PURG_VIDA_JEFE_POR_OLEADA = 2;
const int PURG_VIDA_JEFE_MAX = 300;
// Purgatorio: el golpe de los enemigos sube a 2 y a 3 en estas oleadas.
const int PURG_DANO2_OLEADA = 20;
const int PURG_DANO3_OLEADA = 45;

// Balance global: vida base de cada jefe = max(1, original - 5). Se guarda el
// valor original y se deriva una sola vez; Purgatorio y los encuentros multiples
// escalan desde esta vida base ya ajustada.
const int REDUCCION_VIDA_JEFE = 5;
inline constexpr int vidaBaseJefe(int original) {
    return (original - REDUCCION_VIDA_JEFE < 1) ? 1 : original - REDUCCION_VIDA_JEFE;
}

// Jefe original: arena boss.txt, lluvia de 3 flechas y bombas con aviso.
const int VIDA_JEFE_ORIGINAL = 20;
const int VIDA_JEFE = vidaBaseJefe(VIDA_JEFE_ORIGINAL);
const int JEFE_ESPERA_DISPARO = 90;   // cuadros entre lluvias de flechas (3 s)
const int JEFE_ESPERA_BOMBA = 240;    // cuadros entre bombas (8 s)
const int JEFE_FLECHAS = 3;
const int MAX_BOMBAS = 2;
const int BOMBA_AVISO = 45;           // cuadros de parpadeo antes de explotar (1.5 s)
const int BOMBA_EXPLOSION = 10;       // cuadros que dura la explosion
const int BOMBA_RADIO = 2;            // radio en celdas (cuadrado de 5x5)

// Serpiente: el cuerpo son celdas del historial de la cabeza. Cada PASO cuadros
// avanza una celda; al perder vida acelera (PASO baja hasta SERPIENTE_PASO_MIN).
const int VIDA_SERPIENTE_ORIGINAL = 30;
const int VIDA_SERPIENTE = vidaBaseJefe(VIDA_SERPIENTE_ORIGINAL);
const int SERPIENTE_LARGO = 9;
const int SERPIENTE_LARGO_MAX = 20;
const int SERPIENTE_PASO = 6;
const int SERPIENTE_PASO_MIN = 2;
const int SERPIENTE_HISTORIAL = 64;

// La Copia: imita al jugador (misma velocidad base) y embiste con la espada.
const int VIDA_COPIA_ORIGINAL = 20;
const int VIDA_COPIA = vidaBaseJefe(VIDA_COPIA_ORIGINAL);
const int COPIA_ESPERA_EMBESTIDA = 70;
const int COPIA_EMBESTIDA = 12;

// Mago Mimico: 1 real + 3 copias, todas identicas. El real brilla un cuadro
// cada MIMICO_PISTA cuadros (pista sutil) y clona de nuevo periodicamente.
const int VIDA_MIMICO_ORIGINAL = 16;
const int VIDA_MIMICO = vidaBaseJefe(VIDA_MIMICO_ORIGINAL);
const int MIMICO_COPIAS = 3;
const int MIMICO_CLONA = 300;
const int MIMICO_PISTA = 90;

// Robot: teletransporte con aviso (ROBOT_AVISO cuadros) y recarga larga.
const int VIDA_ROBOT_ORIGINAL = 40;
const int VIDA_ROBOT = vidaBaseJefe(VIDA_ROBOT_ORIGINAL);
const int ROBOT_AVISO = 28;
const int ROBOT_RECARGA = 150;
const int ROBOT_DISPARO = 55;

// El Juego: corazon fijo en el centro y muros hostiles que se mueven y disparan.
const int VIDA_CORAZON_JUEGO_ORIGINAL = 50;
const int VIDA_CORAZON_JUEGO = vidaBaseJefe(VIDA_CORAZON_JUEGO_ORIGINAL);
const int MAX_MUROS = 4;
const int MURO_DISPARO = 70;
const int MURO_ANCHO = 2;
const int MAX_AVISOS = 8;

// Cine del jefe final: cuadros por linea de dialogo y pausas dramaticas.
const int CINE_LINEA = 120;            // tiempo entre lineas (2.6 s)
const int CINE_ENTRADA = 45;          // silencio antes de la primera linea
const int CINE_FUNDIDO = 60;          // cuadros que tardan las paredes en volverse rojas
const int CINE_ANTES_DEL_COMBATE = 70;
const int CINE_ANTES_DE_APAGAR = 90;

// Velocidades en punto fijo (celdas por cuadro x 256). Las celdas de la consola
// son aprox. el doble de altas que de anchas, por eso la velocidad vertical es
// la mitad de la horizontal: asi el movimiento se ve parejo en pantalla.
const int32_t VEL_JUG_X = 128, VEL_JUG_Y = 64;
const int32_t VEL_SOL_X = 48, VEL_SOL_Y = 24;
const int32_t VEL_ARQ_X = 40, VEL_ARQ_Y = 20;
const int32_t VEL_MAG_X = 36, VEL_MAG_Y = 18;
const int32_t VEL_PROY_X = 96, VEL_PROY_Y = 48;
const int32_t VEL_JEFE_X = 32, VEL_JEFE_Y = 16;
const int32_t VEL_COPIA_X = 96, VEL_COPIA_Y = 48;    // misma base que el jugador
const int32_t VEL_MIMICO_X = 24, VEL_MIMICO_Y = 12;
const int32_t VEL_ROBOT_X = 48, VEL_ROBOT_Y = 24;
const int32_t VEL_MURO_X = 48, VEL_MURO_Y = 24;

// Direcciones, acciones que produce el Input Handler, tipos de enemigo y
// estados de los enemigos. Los tipos de jefe viven en el mismo arreglo de
// Entidades para reutilizar movimiento, colisiones, dano y dibujo.
enum Dir { ARRIBA, ABAJO, IZQUIERDA, DERECHA };
enum Accion { NADA, MOVER, ATACAR, PAUSA, SALIR, ENTER, ELEGIR1, ELEGIR2, ELEGIR3 };
enum TipoEnemigo { SOLDADO, ARQUERO, MAGO, JEFE, SERPIENTE, COPIA, MIMICO, ROBOT, CORAZON_JUEGO };
enum EstadoEnemigo { PERSEGUIR, DISPARAR, HERIDO };

// Identificador de cada jefe del recorrido (el orden es el de los hitos).
enum JefeId { JEFE_ORIGINAL, JEFE_SERPIENTE, JEFE_COPIA, JEFE_MIMICO, JEFE_ROBOT, JEFE_JUEGO };

// Registro de jefes: nombre y descripcion corta para el menu debug y el HUD.
inline const char* nombreJefe(int id) {
    static const char* nombres[NUM_JEFES] = {
        "El Guardian", "La Serpiente", "La Copia", "El Mago Mimico", "El Robot", "EL JUEGO"
    };
    return (id >= 0 && id < NUM_JEFES) ? nombres[id] : "?";
}

inline const char* descripcionJefe(int id) {
    static const char* desc[NUM_JEFES] = {
        "Lluvia de flechas y bombas con aviso",
        "Cuerpo largo que acelera al ser herido",
        "Reflejo del jugador que embiste con espada",
        "Mago real entre copias identicas",
        "Se teletransporta y dispara con aviso",
        "Corazon fijo y muros hostiles (final)"
    };
    return (id >= 0 && id < NUM_JEFES) ? desc[id] : "";
}

// Un enemigo es "jefe" si tiene IA propia (no la generica de Enemigos) o si es
// el corazon del juego. Sirve para separar el trato especial en colisiones.
inline bool esTipoJefe(int t) {
    return t == JEFE || t == COPIA || t == MIMICO || t == ROBOT || t == CORAZON_JUEGO;
}

// Relaciona el tipo de entidad de un jefe con su JefeId (-1 si no es jefe).
inline int idJefeDeTipo(int t) {
    switch (t) {
    case JEFE:         return JEFE_ORIGINAL;
    case COPIA:        return JEFE_COPIA;
    case MIMICO:       return JEFE_MIMICO;
    case ROBOT:        return JEFE_ROBOT;
    case CORAZON_JUEGO: return JEFE_JUEGO;
    default:           return -1;
    }
}

// Comando: lo que el Input Handler le entrega al Game Engine (accion + direccion).
// Rect: rectangulo alineado a los ejes en CELDAS (x, y, ancho, alto); es la
// estructura que recibe la rutina colisiones().
struct Comando { Accion accion; Dir dir; };
struct Rect { int32_t x, y, ancho, alto; };

// Nombre de cada uno de los 15 mapas (mapa1.txt ... mapa15.txt) para mostrarlo en el HUD.
inline const char* nombreMapa(int i) {
    static const char* nombres[NUM_MAPAS] = {
        "Clasico", "Cruz", "Cuatro cuartos", "Barras", "Columnas",
        "Serpiente", "Pasillos", "Anillos", "Zigzag", "Gemelos",
        "Aspa", "Fortaleza", "Puertas", "Espiral", "Campos"
    };
    return nombres[i];
}

// Conversion celda <-> punto fijo. Para dibujar o comparar se usa la posicion
// desplazada FP_BITS a la derecha (la celda).
inline int32_t aFijo(int celda) { return celda << FP_BITS; }
inline int aCelda(int32_t fijo) { return fijo >> FP_BITS; }

// Parametros de copiar_sprite(): buffer de pantalla (con su ancho y alto), el
// sprite (con su ancho y alto) y la celda del buffer donde se dibuja.
struct DatosSprite {
    char* buffer;
    int32_t bufAncho;
    int32_t bufAlto;
    const char* sprite;
    int32_t spAncho;
    int32_t spAlto;
    int32_t x;
    int32_t y;
};

// RUTINAS CRITICAS (interfaz C). En la Etapa 3 se reemplazan por ensamblador AA32
// con exactamente esta misma firma (AAPCS: r0-r3 y el quinto parametro por pila).
//  - mover_entidades(pos, vel, n): pos[i] += vel[i] para n enteros (pares x,y).
//  - colisiones(a, na, b, nb, res): res[i*nb + j] = 1 si a[i] y b[j] se traslapan, 0 si no.
//  - copiar_sprite(d): copia el sprite al buffer saltando espacios y recortando bordes.
extern "C" {
    void mover_entidades(int32_t* pos, const int32_t* vel, uint32_t n);
    void colisiones(const Rect* a, uint32_t na, const Rect* b, uint32_t nb, uint8_t* res);
    void copiar_sprite(DatosSprite* d);
}


// DECLARACIONES DE LOS MODULOS (mismos bloques del diseno de la Etapa 1)

// ARENA: cuadricula de 60x20 con paredes ('#'). Se carga de un archivo de texto;
// si no existe, se genera una arena por defecto. Fuera de la arena cuenta como pared.
class Arena {
public:
    Arena();
    bool cargar(const char* ruta);
    void generarPorDefecto();
    void generarSoloBordes();
    bool esPared(int cx, int cy) const;
    bool lineaLibre(int x0, int y0, int x1, int y1) const;
    void libreCerca(int& cx, int& cy) const;
private:
    char celdas[ARENA_H][ARENA_W];
    void bloque(int x0, int y0, int x1, int y1);
};

const int NINGUNA = -1;

//INPUT HANDLER
// KeyboardReader: configura ncurses y lee una tecla sin esperar.
class KeyboardReader {
public:
    void iniciarNcurses();
    int leerTecla();
    void cerrarNcurses();
};

// InputBuffer: cola circular de 8 teclas; si se llena descarta la mas vieja.
class InputBuffer {
public:
    void guardar(int tecla);
    int siguiente();
private:
    int datos[MAX_BUFFER_TECLAS];
    int inicio = 0;
    int cantidad = 0;
};

// ActionMapper: traduce una tecla a un Comando (flechas/WASD, espacio, P, Q, Enter).
class ActionMapper {
public:
    bool traducir(int tecla, Comando& cmd) const;
};

// InputHandler: junta los tres anteriores; leerComandos() entrega los comandos del cuadro.
class InputHandler {
public:
    void iniciar();
    void cerrar();
    std::vector<Comando> leerComandos();
    // Teclas crudas para las pantallas que necesitan texto (password y debug).
    std::vector<int> leerTeclas();
private:
    KeyboardReader teclado;
    InputBuffer cola;
    ActionMapper mapa;
};

// MEJORAS Y TIENDA
// EfectosMejoras guarda los valores de combate que pueden cambiar las mejoras. Se
// inicializa con los valores base del juego (VIDA_JUGADOR, GOLPE_ESPERA, ...), asi
// que sin mejoras todo se comporta exactamente igual que antes.
struct EfectosMejoras {
    int vidaMax = VIDA_JUGADOR;
    int esperaGolpe = GOLPE_ESPERA;
    int danoEspada = 1;
    int alcanceExtra = 0;
    int inmuneCuadros = INMUNE_JUGADOR;
    int empujeCeldas = EMPUJE_CELDAS;
    int aturdirCuadros = ATURDIR_CUADROS;
    int curacionCorazon = 1;
    bool escudo = false;
    bool escudoListo = false;
    int escudoTimer = 0;
};

// Catalogo de mejoras. Cada una se adquiere una sola vez por partida (ninguna
// acumula), por eso la tienda nunca repite una mejora ya conseguida.
enum TipoMejora {
    M_NUCLEO, M_REFLEJOS, M_GOLPE_FUERTE, M_ALCANCE, M_FIREWALL,
    M_EMPUJE, M_ATURDIR, M_MEDICO, M_ESCUDO, M_TOTAL
};

struct MejoraDef {
    const char* nombre;
    const char* descripcion;
};

inline const MejoraDef& definicionMejora(int t) {
    static const MejoraDef defs[M_TOTAL] = {
        { "Nucleo Reforzado",     "+1 de vida maxima (y cura 1 punto)" },
        { "Reflejos Rapidos",     "El ataque espera 2 cuadros menos" },
        { "Golpe Pesado",         "La espada hace 2 de dano por golpe" },
        { "Alcance Extendido",    "+1 celda de alcance con la espada" },
        { "Firewall Reforzado",   "Invulnerabilidad 30 -> 40 cuadros" },
        { "Empuje Potente",       "El empuje de enemigos 4 -> 6 celdas" },
        { "Protocolo Aturdidor",  "Aturdimiento de enemigos 35 -> 45" },
        { "Datos Medicos",        "Los corazones curan 2 en vez de 1" },
        { "Escudo de Emergencia", "Bloquea un golpe; recarga cada 300 cuadros" },
    };
    return defs[t];
}

// TiendaMejoras: ofrece 3 mejoras al azar entre las que el jugador todavia no
// tiene, aplica la elegida a EfectosMejoras y no permite una segunda eleccion en
// la misma visita.
class TiendaMejoras {
public:
    void reiniciar();
    bool abrir();                       // false si ya no quedan mejoras por comprar
    void cerrar() { abierta = false; }
    bool activa() const { return abierta; }
    int numOfertas() const { return (int)ofertas.size(); }
    int oferta(int i) const { return ofertas[i]; }
    bool elegir(int i, EfectosMejoras& fx);
    static void aplicarMejora(int tipo, EfectosMejoras& fx);
    // El menu debug aplica mejoras sin comprarlas; se marcan para que la tienda
    // no vuelva a ofrecerlas durante esa partida.
    void marcarAdquirida(int t) { if (t >= 0 && t < M_TOTAL) adquiridas[t] = true; }
private:
    bool abierta = false;
    bool adquiridas[M_TOTAL] = {};
    std::vector<int> ofertas;
};

// Configuracion del menu debug (MothLogic). Vive en el GameEngine mientras se
// navega el menu y se reinicia al volver al menu principal o iniciar una partida
// normal, para que ningun modificador se filtre a una sesion normal.
struct ConfigDebug {
    ModoJuego modo = MODO_HISTORIA;
    bool vidaInfinita = false;
    bool simultaneo = true;
    bool habilidades[M_TOTAL] = {};
    long long oleadaInicial = 1;
    EncuentroDebug encuentro = ENC_NORMAL;
    bool jefes[NUM_JEFES] = {};

    void reiniciar() { *this = ConfigDebug(); }
    int numJefesSeleccionados() const {
        int n = 0;
        for (int i = 0; i < NUM_JEFES; i++) if (jefes[i]) n++;
        return n;
    }
    int numHabilidadesActivas() const {
        int n = 0;
        for (int i = 0; i < M_TOTAL; i++) if (habilidades[i]) n++;
        return n;
    }
};

//ENTITY SYSTEM
// Entidades: arreglos contiguos de tamano fijo (maximo MAX_ENT) con la posicion,
// velocidad, posicion anterior, vida, estado, etc. de cada entidad. Se usa para
// enemigos, proyectiles y corazones. eliminar() copia la ultima entidad sobre la
// borrada, asi nunca quedan huecos y las rutinas recorren los arreglos de corrido.
struct Entidades {
    int32_t pos[2 * MAX_ENT] = {};
    int32_t vel[2 * MAX_ENT] = {};
    int32_t prev[2 * MAX_ENT] = {};
    int32_t vida[MAX_ENT] = {};
    int32_t estado[MAX_ENT] = {};
    int32_t tipo[MAX_ENT] = {};
    int32_t espera[MAX_ENT] = {};
    int32_t parpadeo[MAX_ENT] = {};
    int32_t inmune[MAX_ENT] = {};
    int32_t aturdido[MAX_ENT] = {};
    int32_t desvio[MAX_ENT] = {};
    int32_t desvioVel[2 * MAX_ENT] = {};
    int32_t bombaEspera[MAX_ENT] = {};   // solo la usa el jefe
    int32_t fase[MAX_ENT] = {};          // contador propio de cada jefe
    int32_t aux[MAX_ENT] = {};           // segundo contador / recarga
    int32_t obj[2 * MAX_ENT] = {};       // objetivo (teletransporte, embestida)
    uint32_t n = 0;

    bool agregar(int t, int v, int32_t x, int32_t y, int32_t vx, int32_t vy);
    void eliminar(uint32_t i);
    // El jefe ocupa 2x2 celdas; el resto de las entidades ocupa 1x1.
    Rect rect(uint32_t i) const {
        int lado = (tipo[i] == JEFE) ? 2 : 1;
        return Rect{ aCelda(pos[2 * i]), aCelda(pos[2 * i + 1]), lado, lado };
    }
};

// Jugador: posicion, vida, invulnerabilidad, y la zona de golpe de su ataque.
class Jugador {
public:
    int32_t pos[2], vel[2], prev[2];
    int vida;
    int vidaMax;
    int inmune;
    int inmuneCuadros;
    int espera;
    int esperaGolpe;
    int golpe;
    int alcanceExtra;
    bool vidaInfinita;            // bandera real de vida infinita (no un numero grande)
    Dir mira;
    Dir dirGolpe;

    void reiniciar(int cx, int cy);
    void aplicarMejoras(const EfectosMejoras& fx);
    void leerComandos(const std::vector<Comando>& cmds);
    void actualizar();
    bool recibirDano(int dano = 1);
    Rect rect() const;
    Rect zonaGolpe() const;
    bool golpeActivo() const { return golpe > 0; }
    // Verdadero solo en el cuadro en que empezo un ataque nuevo (no en cada
    // cuadro que el ataque sigue activo ni mientras se mantiene la tecla).
    bool inicioAtaque() const { return ataqueIniciado; }
    // Verdadero solo si el ultimo recibirDano() realmente quito vida.
    bool danoAplicado() const { return danoSufrido; }
    void activarVidaInfinita(bool activa) { vidaInfinita = activa; }
private:
    int quiereX, quiereY, mantenerX, mantenerY;
    bool quiereAtacar;
    bool ataqueIniciado = false;
    bool danoSufrido = false;
};

// FnDisparo: funcion que el Game Engine le entrega a los enemigos para crear
// proyectiles (los modulos no se conocen entre si, todo pasa por el motor).
typedef std::function<void(int32_t x, int32_t y, int32_t vx, int32_t vy)> FnDisparo;

// Enemigos: IA por estados (perseguir, disparar, herido), movimiento y dano.
// 'nivel' es la oleada actual: con oleadas infinitas la velocidad sube de a poco
// (con tope) para que el desafio crezca sin volverse imposible de golpe.
namespace Enemigos {
    bool agregar(Entidades& e, int tipo, int vida, int32_t x, int32_t y);
    void actualizar(Entidades& e, const int32_t* posJugador, const FnDisparo& disparar, int nivel = 1);
    void mover(Entidades& e);
    bool recibirDano(Entidades& e, uint32_t i, int dano = 1);
    void aturdir(Entidades& e, uint32_t i, int cuadros);
}

// Proyectiles: crean y mueven en linea recta los disparos de Arqueros y Magos.
namespace Proyectiles {
    bool crear(Entidades& p, int32_t x, int32_t y, int32_t vx, int32_t vy);
    void mover(Entidades& p);
}

// FnBomba: el Game Engine la entrega al jefe para colocar una bomba en una celda
// libre. La posicion la elige el motor, que conoce la arena y al jugador.
typedef std::function<void()> FnBomba;

// Jefe: IA propia del jefe final. Vive en el mismo arreglo de Entidades que los
// demas enemigos para reutilizar movimiento, colisiones, dano y dibujo.
namespace Jefe {
    bool agregar(Entidades& e, int32_t x, int32_t y);
    void actualizar(Entidades& e, const int32_t* jugador, const FnDisparo& disparar, const FnBomba& bomba);
}

// SERPIENTE: la cabeza y el cuerpo se guardan aparte de Entidades porque el cuerpo
// es un historial de celdas (no entidades independientes). Asi el indice de cada
// segmento nunca se corre al eliminar y el cuerpo no puede "romperse".
struct SerpienteJefe {
    bool activa = false;
    int32_t vida = 0, vidaMax = 0;
    int largo = SERPIENTE_LARGO;
    int dir = DERECHA;
    int32_t cuerpo[SERPIENTE_HISTORIAL][2] = {};   // cuerpo[0] es la cabeza
    int celdas = 0;                                 // cuantas celdas de cuerpo son validas
    int paso = SERPIENTE_PASO;
    int espera = 0;
    int parpadeo = 0;
    int inmune = 0;

    void reiniciar(int32_t x, int32_t y, int dir0);
    void actualizar(const Arena& arena, const int32_t* jugador);
    // Rect 1x1 de cada segmento (para colisiones y dibujo).
    void rects(Rect* out, int& n) const;
};

// COPIA: reflejo del jugador. Persigue con la misma velocidad y embiste con la
// espada; su identidad esta en imitar el movimiento y el ataque del jugador.
namespace Copia {
    bool agregar(Entidades& e, int32_t x, int32_t y);
    void actualizar(Entidades& e, const int32_t* jugador);
}

// Mago Mimico: 'estado' 1 = mago real, 0 = copia descartable. Todas se dibujan igual.
namespace Mimico {
    bool agregar(Entidades& e, int32_t x, int32_t y);
    void actualizar(Entidades& e, const Arena& arena, const int32_t* jugador, const FnDisparo& disparar);
    void clonar(Entidades& e, const Arena& arena);
}

// Robot: se teletransporta con aviso previo (la marca vive en el arreglo 'avisos').
namespace Robot {
    bool agregar(Entidades& e, int32_t x, int32_t y);
    void actualizar(Entidades& e, Entidades& avisos, const Arena& arena,
                    const int32_t* jugador, const FnDisparo& disparar);
}

// WAVE MANAGER 
// FnAgregar: funcion que el Game Engine le entrega al Enemy Spawner para agregar
// un enemigo al Entity System.
typedef std::function<bool(int tipo, int vida, int32_t x, int32_t y)> FnAgregar;

// WaveCounter: cuenta las oleadas y detecta cuando termina una (ya no quedan enemigos).
class WaveCounter {
public:
    void reiniciar() { oleada = 0; }
    // Contador de 64 bits: la progresion es infinita y admite oleadas enormes.
    void fijar(long long n) {
        if (n < 0) n = 0;
        if (n > WAVE_MAX) n = WAVE_MAX;
        oleada = n;
    }
    void subir() { if (oleada < WAVE_MAX) oleada++; }
    long long actualLL() const { return oleada; }
    int actual() const { return oleada > 0x7fffffffLL ? 0x7fffffff : (int)oleada; }
    bool terminada(uint32_t vivos) const { return vivos == 0; }
private:
    long long oleada = 0;
};

// DifficultyScaler: cuantos enemigos salen (2n-1), de que tipo y con cuanta vida.
// Todo se calcula con enteros de 64 bits y luego se acota, para que oleadas muy
// altas no desborden ni generen cantidades absurdas.
class DifficultyScaler {
public:
    int cantidad(long long oleada) const;
    int tipo(long long oleada, int i, bool purgatorio = false) const;
    int vida(long long oleada, int tipo, bool purgatorio = false) const;
    // Escala de velocidad en punto fijo (256 = 1x), con tope.
    int32_t velocidad(long long oleada) const;
};

// EnemySpawner: elige un punto libre y lejos del jugador y crea el enemigo.
class EnemySpawner {
public:
    void elegirPunto(const Arena& arena, int jx, int jy, int& cx, int& cy) const;
    bool crear(int tipo, int vida, int cx, int cy, const FnAgregar& agregar) const;
};

// WaveManager: coordina los tres anteriores para lanzar una oleada.
class WaveManager {
public:
    void reiniciar() { contador.reiniciar(); }
    void configurar(bool esPurgatorio) { purgatorio = esPurgatorio; }
    // Fija la oleada ya completada (para empezar en la oleada N se fija N-1:
    // el primer lanzar() sube a N y no se repiten oleadas anteriores).
    void fijarOleada(long long completada) { contador.fijar(completada); }
    int oleadaActual() const { return contador.actual(); }
    long long oleadaActualLL() const { return contador.actualLL(); }
    bool esPurgatorio() const { return purgatorio; }
    bool terminada(uint32_t vivos) const { return contador.terminada(vivos); }
    void lanzar(const Arena& arena, int jx, int jy, const FnAgregar& agregar);
    const DifficultyScaler& dificultadActual() const { return dificultad; }
private:
    WaveCounter contador;
    DifficultyScaler dificultad;
    EnemySpawner spawner;
    bool purgatorio = false;
};

// RENDER SYSTEM 
// Colores (pares de ncurses).
enum Color { C_ROJO = 1, C_VERDE, C_AMARILLO, C_MAGENTA, C_CIAN, C_BLANCO, C_AZUL };

// Sprite: dibujo de caracteres (ancho x alto) guardado fila por fila.
struct Sprite {
    const char* datos;
    int ancho;
    int alto;
};

// ASCIISpriteMgr: guarda los sprites del jugador, enemigos, proyectiles, golpe y corazon.
class ASCIISpriteMgr {
public:
    void cargar();
    Sprite jugador, soldado, arquero, mago, jefe;
    Sprite copia, robot, corazonJuego;
    Sprite protH, protV, protM;
    Sprite golpe, marca, corazon;
    static bool visible(int parpadeo) { return parpadeo % 2 == 0; }
};

// BarraJefe: vida y nombre de un jefe activo para el HUD (puede haber varios).
struct BarraJefe {
    const char* nombre;
    int vida;
    int vidaMax;
};

// DatosHUD: datos que el HUD solo LEE para mostrar (vida, oleada, enemigos, puntos, mapa).
struct DatosHUD {
    int vida;
    int vidaMax;
    bool vidaInfinita;
    long long oleada;
    int enemigos;
    int puntaje;
    const char* mapa;
    bool esperando;
    bool escudo;
    bool escudoListo;
    int escudoTimer;
    bool modoPurgatorio;
    int nJefes;
    BarraJefe jefes[MAX_BARRAS_JEFE];
};

// Renderer: dibuja todo primero en un buffer de caracteres (no en la pantalla) por
// capas: arena, entidades y al final el HUD; luego lo copia a ncurses y llama a
// refresh() una sola vez por cuadro para evitar parpadeos.
class Renderer {
public:
    void iniciar(bool conPantalla = true);
    void limpiar();
    // 'rojo' (0..100) funde los bordes de azul a rojo en el jefe final.
    void pintarArena(const Arena& arena, int rojo = 0);
    void pintarEntidades(const Arena& arena, const Jugador& j, const Entidades& enemigos, const Entidades& proy, const Entidades& corazones);
    void pintarBombas(const Entidades& bombas);
    void pintarSprite(const Sprite& s, int cx, int cy, int color);
    // Escribe un caracter directamente en una celda de la arena (capas de jefes).
    void pintarCaracter(int cx, int cy, char ch, int color);
    void limpiarZona(int x, int y, int ancho, int alto);
    void texto(int x, int y, const std::string& s, int color);
    void textoCentrado(int y, const std::string& s, int color);
    // Version UTF-8: guarda un caracter (1 a 4 bytes) por celda del buffer.
    void textoUTF8(int x, int y, const std::string& s, int color);
    void textoUTF8Centrado(int y, const std::string& s, int color);
    static int anchoUTF8(const std::string& s);
    // Centra la camara en la celda del jugador sin salirse del mapa.
    void centrarCamara(int jugX, int jugY);
    // Marca una zona para que se dibuje en video inverso (opcion seleccionada).
    void resaltar(int x, int y, int ancho);
    void refrescar();
    bool terminalSuficiente() const;
private:
    int camX = 0, camY = 0;
    bool enVista(int sx, int sy) const;
    ASCIISpriteMgr sprites;
    char buf[PANT_H][PANT_W];
    unsigned char col[PANT_H][PANT_W];
    std::string u8[PANT_H][PANT_W];
    bool inv[PANT_H][PANT_W];
    bool hayColor = false;
    bool pantalla = true;
};

// HUDManager: vida, oleada, puntos, menu, pausa y pantalla de derrota. Nunca cambia datos del juego.
class HUDManager {
public:
    static void dibujar(Renderer& r, const DatosHUD& d);
    static void boot(Renderer& r, int cuadro);
    static void menu(Renderer& r, const std::vector<std::string>& titulo, int seleccion);
    static void password(Renderer& r, const std::string& entrada, const std::string& error, int cuadro);
    static void debugMenu(Renderer& r, const ConfigDebug& cfg, int seccion, int seleccion,
                          bool editandoOleada, const std::string& bufferOleada,
                          const std::string& mensaje, int cuadro);
    static void opciones(Renderer& r, int seleccion, int volumen);
    static void creditos(Renderer& r);
    static void victoria(Renderer& r, int puntaje);
    static void pausa(Renderer& r);
    static void derrota(Renderer& r, const DatosHUD& d);
    static void tienda(Renderer& r, const TiendaMejoras& t, int rondas, long long siguienteOleada);
    // Cine del jefe final: lineas de dialogo centradas sobre la arena.
    static void dialogo(Renderer& r, const std::vector<std::string>& lineas, int linea);
};

// GAME ENGINE
// CollisionDetector: usa la rutina colisiones() (parte critica) y ademas frena el
// movimiento contra las paredes devolviendo la entidad a su posicion anterior.
class CollisionDetector {
public:

    const uint8_t* comparar(const Rect* a, uint32_t na, const Rect* b, uint32_t nb);

    static void frenarContraPared(const Arena& arena, int32_t* pos, const int32_t* prev);
    // Igual, pero para el cuerpo completo 2x2 del jefe.
    static void frenarContraPared2x2(const Arena& arena, int32_t* pos, const int32_t* prev);

    static void desplazarSinPared(const Arena& arena, int32_t* pos, int32_t* prev, int32_t dx, int32_t dy);

private:
    uint8_t res[MAX_ENT * MAX_ENT];
};

// BenchCuadro: resultados del modo de rendimiento (--bench N), en microsegundos por cuadro.
struct BenchCuadro {
    int n = 0;
    int cuadros = 0;
    bool conPantalla = false;
    double total_us = 0;
    double logica_us = 0;
    double pintar_us = 0;
    double refresco_us = 0;
};

void reporteBench(const BenchCuadro& b);

// Estados de la partida: arranque, menu, submenus, jugando, pausa, tienda, fin y
// la cinematica del jefe final. En E_CINE no corre la logica normal: la maneja
// GameEngine::actualizarCine().
enum EstadoPartida { E_BOOT, E_MENU, E_OPCIONES, E_CREDITOS, E_PASSWORD, E_DEBUG, E_JUGANDO, E_PAUSA, E_TIENDA, E_FIN, E_VICTORIA, E_CINE };

extern volatile std::sig_atomic_t senalSalir;
void instalarSenales();

// StateManager: maquina de estados. Boot -> menu; menu -Enter-> jugando/opciones/
// creditos/salida; vida 0 -> fin de partida -Enter-> menu. Q sale desde el juego,
// pero en los submenus Q/Esc vuelven al menu. Solo en 'jugando' corre la logica.
class StateManager {
public:
    EstadoPartida actual() const { return estado; }
    // 'navegar' se pone en true cuando UP/DOWN cambian la opcion seleccionada.
    void procesar(const Comando& c, bool& iniciarPartida, bool& salir, bool& navegar);
    void derrota() { estado = E_FIN; }
    void victoria() { estado = E_VICTORIA; }
    void forzarJugando() { estado = E_JUGANDO; }
    void terminarBoot() { estado = E_MENU; }
    void abrirDebug() { estado = E_DEBUG; }
    void volverAlMenu() { estado = E_MENU; }
    void fijarModo(ModoJuego m) { modo = m; }
    int seleccionMenu() const { return selMenu; }
    int seleccionOpciones() const { return selOpc; }
    int volumen() const { return vol; }
    ModoJuego modoJuego() const { return modo; }
    // La tienda congela la partida: mientras el estado sea E_TIENDA no corre logica().
    void abrirTienda() { estado = E_TIENDA; }
    void cerrarTienda() { estado = E_JUGANDO; }
    // Cinematica del jefe final: congela la logica igual que la tienda.
    void iniciarCine() { estado = E_CINE; }
    void cerrarCine() { estado = E_JUGANDO; }
private:
    EstadoPartida estado = E_BOOT;
    int selMenu = 0;
    int selOpc = 0;
    int vol = 60;              // 0..100, se conserva durante toda la sesion
    ModoJuego modo = MODO_HISTORIA;
};

// GameEngine: director del juego. Es el unico que conecta los modulos entre si:
// en cada cuadro lee comandos, actualiza entidades, revisa colisiones, pide la
// siguiente oleada 
class GameEngine {
public:
    GameEngine() {}
    int ejecutar();

    BenchCuadro benchmark(int n, bool conPantalla);
private:
    int mapa = 0;
    ModoJuego modo = MODO_HISTORIA;
    Arena arena;
    InputHandler input;
    StateManager estados;
    Renderer render;
    WaveManager oleadas;
    CollisionDetector colisionador;
    Jugador jugador;
    Entidades enemigos;
    Entidades proyectiles;
    Entidades corazones;
    EfectosMejoras efectos;
    TiendaMejoras tienda;
    int rondasCompletadas = 0;
    int puntaje = 0;
    bool esperando = true;
    int pausaOleada = 0;
    bool salir = false;
    int bootFrame = 0;
    std::vector<std::string> titulo;
    Entidades bombas;
    Entidades muros;      // muros hostiles del jefe final
    Entidades avisos;     // marcas de teletransporte / avisos del robot
    SerpienteJefe serpiente;
    bool jefeActivo = false;
    bool jefesEncuentro[NUM_JEFES] = {};       // jefes que forman el encuentro actual
    bool jefesAbatidos[NUM_JEFES] = {};        // jefes ya vencidos en este encuentro
    int numJefesEncuentro = 0;
    int vidaMaxJefe[NUM_JEFES] = {};           // vida maxima de cada jefe en curso
    bool jefesVencidos[NUM_JEFES] = {};        // registro de derrotas de la Historia
    bool corazonRoto = false;                  // el corazon del juego llego a 0
    bool partidaGanada = false;                // el final de Historia ya se disparo
    int ultimoJefePurg = -1;                   // evita repetir jefe en Purgatorio
    // Modificadores temporales: solo afectan la partida que se inicia desde el
    // password o el menu debug y se limpian al volver al menu principal.
    bool usarDebug = false;
    bool hpInfinitaSesion = false;
    ConfigDebug configDebug;
    // Pantalla de password.
    std::string passwordEntrada;
    std::string passwordError;
    int passwordCuadro = 0;
    // Menu debug: seccion activa, fila seleccionada y edicion de oleada.
    int debugSeccion = 0;
    int debugSel = 0;
    bool debugEditandoOleada = false;
    std::string debugBufferOleada;
    std::string debugMensaje;
    int debugCuadro = 0;
    Audio audio;

    // Cine del jefe final: fase 0 = llegada, fase 1 = despedida, -1 = inactivo.
    int cineFase = -1;
    int cineTimer = 0;
    int cineLinea = 0;
    int rojoBorde = 0;                         // 0..100 fundido de bordes a rojo

    void cargarTitulo();
    void cargarMapa(int i);
    void siguienteMapa();
    void empujarEnemigo(uint32_t j);
    void inicializar();
    void nuevaPartida(int mapaFijo = -1);
    void cuadro();
    void logica(const std::vector<Comando>& cmds);
    void actualizarEntidades();
    bool revisarColisiones();
    bool danoAlJugador();
    void actualizarAudio();
    void limpiarMuertos();
    void soltarCorazon(int32_t x, int32_t y);
    void recogerCorazones();
    void pedirOleada();
    void procesarTienda(const std::vector<Comando>& cmds);
    void iniciarEncuentroJefes(const int* ids, int n);
    void terminarJefe();
    int jefeParaOleada(long long oleada) const;
    void elegirJefesEncuentro(long long oleada, int* ids, int& n);
    void elegirJefesPurgatorio(long long oleada, int* ids, int& n);
    void elegirJefesDebug(int* ids, int& n);
    void procesarPassword(const std::vector<int>& teclas);
    void procesarDebug(const std::vector<int>& teclas);
    void sincronizarEstado(EstadoPartida antes);
    void reiniciarTransitorios();
    void iniciarPartidaPassword();
    void iniciarPartidaDebug();
    static int filasSeccionDebug(int seccion);
    bool todosJefesAbatidos() const;
    bool vidaDeJefe(int id, int& vida, int& vidaMax) const;
    int danoEnemigo() const;
    int pctVidaJefe() const;
    void colocarBomba();
    void actualizarBombas();
    void actualizarEscudo();
    bool escudoAbsorbe();
    void actualizarMuros();
    void actualizarAvisos();
    void golpearJefes(uint32_t j);
    void iniciarJuegoFinal();
    void iniciarCineFinal();
    void actualizarCine();
    void pintarExtras();
    void pintar();
    void dibujar();
    void controlarTiempo(const timespec& inicio);
    void celdaLibreAleatoria(int& cx, int& cy) const;
};


#ifndef USAR_ASM

extern "C" {

// Suma la velocidad a la posicion: n es la cantidad de enteros (2 por entidad: x, y).
void mover_entidades(int32_t* pos, const int32_t* vel, uint32_t n) {
    for (uint32_t i = 0; i < n; i++)
        pos[i] += vel[i];
}

// Para cada pareja (i, j) escribe en res[i*nb + j] un 1 si los rectangulos a[i] y
// b[j] se traslapan (prueba de ejes alineados) y un 0 si no.
void colisiones(const Rect* a, uint32_t na, const Rect* b, uint32_t nb, uint8_t* res) {
    for (uint32_t i = 0; i < na; i++) {
        for (uint32_t j = 0; j < nb; j++) {
            bool toca = a[i].x < b[j].x + b[j].ancho && a[i].x + a[i].ancho > b[j].x &&
                        a[i].y < b[j].y + b[j].alto && a[i].y + a[i].alto > b[j].y;
            res[i * nb + j] = toca ? 1 : 0;
        }
    }
}

// Copia el sprite al buffer en (d->x, d->y): salta los espacios (para no borrar lo
// que esta debajo) y recorta lo que se salga de los bordes del buffer.
void copiar_sprite(DatosSprite* d) {
    for (int32_t f = 0; f < d->spAlto; f++) {
        int32_t by = d->y + f;
        if (by < 0 || by >= d->bufAlto) continue;
        for (int32_t c = 0; c < d->spAncho; c++) {
            int32_t bx = d->x + c;
            if (bx < 0 || bx >= d->bufAncho) continue;
            char ch = d->sprite[f * d->spAncho + c];
            if (ch == ' ') continue;
            d->buffer[by * d->bufAncho + bx] = ch;
        }
    }
}

}

#endif

// IMPLEMENTACION

// Arena 
Arena::Arena() { 
    generarPorDefecto(); 
}

// Rellena de paredes el rectangulo de celdas (x0,y0)-(x1,y1) (ambos inclusive).
void Arena::bloque(int x0, int y0, int x1, int y1) {
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++)
            celdas[y][x] = '#';
}

// Arena de respaldo: borde de paredes mas 8 obstaculos, equivalente a mapa1.txt.
void Arena::generarPorDefecto() {
    memset(celdas, ' ', sizeof(celdas));
    bloque(0, 0, ARENA_W - 1, 0);
    bloque(0, ARENA_H - 1, ARENA_W - 1, ARENA_H - 1);
    bloque(0, 0, 0, ARENA_H - 1);
    bloque(ARENA_W - 1, 0, ARENA_W - 1, ARENA_H - 1);
    bloque(15, 6, 19, 8);
    bloque(70, 6, 74, 8);
    bloque(15, 21, 19, 23);
    bloque(70, 21, 74, 23);
    bloque(39, 9, 50, 9);
    bloque(39, 20, 50, 20);
    bloque(30, 12, 30, 17);
    bloque(59, 12, 59, 17);
}

// Arena del jefe: solo el borde rectangular, sin ningun obstaculo interior.
void Arena::generarSoloBordes() {
    memset(celdas, ' ', sizeof(celdas));
    bloque(0, 0, ARENA_W - 1, 0);
    bloque(0, ARENA_H - 1, ARENA_W - 1, ARENA_H - 1);
    bloque(0, 0, 0, ARENA_H - 1);
    bloque(ARENA_W - 1, 0, ARENA_W - 1, ARENA_H - 1);
}

// Carga una arena desde un archivo de texto de 20 filas: '#' es pared y cualquier
// otro caracter es piso. Devuelve false (sin modificar la arena) si faltan filas.
bool Arena::cargar(const char* ruta) {
    std::ifstream f(ruta);
    if (!f) return false;
    char tmp[ARENA_H][ARENA_W];
    std::string linea;
    int fila = 0;
    while (fila < ARENA_H && std::getline(f, linea)) {
        for (int c = 0; c < ARENA_W; c++)
            tmp[fila][c] = (c < (int)linea.size() && linea[c] == '#') ? '#' : ' ';
        fila++;
    }
    if (fila < ARENA_H) return false;
    memcpy(celdas, tmp, sizeof(celdas));
    return true;
}

// true si la celda es pared; todo lo que queda fuera de la arena tambien cuenta como pared.
bool Arena::esPared(int cx, int cy) const {
    if (cx < 0 || cy < 0 || cx >= ARENA_W || cy >= ARENA_H) return true;
    return celdas[cy][cx] == '#';
}

// Linea de Bresenham entre dos celdas: true si no hay paredes en el camino (tampoco
// se puede pasar por una esquina diagonal cerrada). Se usa para que el golpe no atraviese paredes.
bool Arena::lineaLibre(int x0, int y0, int x1, int y1) const {
    int dx = std::abs(x1 - x0), dy = std::abs(y1 - y0);
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int err = dx - dy;
    int x = x0, y = y0;
    while (x != x1 || y != y1) {
        int e2 = 2 * err;
        int ox = x, oy = y;
        if (e2 > -dy) { err -= dy; x += sx; }
        if (e2 < dx) { err += dx; y += sy; }
        if (x != ox && y != oy && esPared(ox + sx, oy) && esPared(ox, oy + sy)) return false;
        if (esPared(x, y)) return false;
    }
    return true;
}

// Mueve (cx, cy) a la celda libre mas cercana (busqueda en anillos crecientes).
void Arena::libreCerca(int& cx, int& cy) const {
    for (int r = 0; r < ARENA_W; r++) {
        for (int dy = -r; dy <= r; dy++) {
            for (int dx = -r; dx <= r; dx++) {
                if (!esPared(cx + dx, cy + dy)) {
                    cx += dx;
                    cy += dy;
                    return;
                }
            }
        }
    }
}

// Input Handler 
// Configura la consola una sola vez: sin esperar Enter, sin eco, teclas especiales,
// lectura que no bloquea y cursor oculto.
void KeyboardReader::iniciarNcurses() {
    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    nodelay(stdscr, TRUE);
    curs_set(0);
    set_escdelay(25);
}

// Lee una tecla con getch(); si no se apreto nada devuelve NINGUNA.
int KeyboardReader::leerTecla() {
    int t = getch();
    return t == ERR ? NINGUNA : t;
}

void KeyboardReader::cerrarNcurses() { 
    endwin(); 
}

// Agrega la tecla al final de la cola circular; si esta llena descarta la mas vieja.
void InputBuffer::guardar(int tecla) {
    if (cantidad == MAX_BUFFER_TECLAS) {
        inicio = (inicio + 1) % MAX_BUFFER_TECLAS;
        cantidad--;
    }
    datos[(inicio + cantidad) % MAX_BUFFER_TECLAS] = tecla;
    cantidad++;
}
// Saca la tecla mas antigua devuelve NINGUNA si la cola esta vacia.
int InputBuffer::siguiente() {
    if (cantidad == 0) return NINGUNA;
    int t = datos[inicio];
    inicio = (inicio + 1) % 8;
    cantidad--;
    return t;
}

// Busca la tecla en la tabla de controles devuelve false si la tecla no hace nada
bool ActionMapper::traducir(int tecla, Comando& cmd) const {
    switch (tecla) {
    case KEY_UP: case 'w': case 'W': cmd = Comando{ MOVER, ARRIBA }; return true;
    case KEY_DOWN: case 's': case 'S': cmd = Comando{ MOVER, ABAJO }; return true;
    case KEY_LEFT: case 'a': case 'A': cmd = Comando{ MOVER, IZQUIERDA }; return true;
    case KEY_RIGHT: case 'd': case 'D': cmd = Comando{ MOVER, DERECHA }; return true;
    case ' ': case 'j': case 'J': cmd = Comando{ ATACAR, ARRIBA }; return true;
    case 'p': case 'P': cmd = Comando{ PAUSA, ARRIBA }; return true;
    case 'q': case 'Q': case TECLA_ESC: cmd = Comando{ SALIR, ARRIBA }; return true;
    case '\n': case '\r': case KEY_ENTER: cmd = Comando{ ENTER, ARRIBA }; return true;
    case '1': cmd = Comando{ ELEGIR1, ARRIBA }; return true;
    case '2': cmd = Comando{ ELEGIR2, ARRIBA }; return true;
    case '3': cmd = Comando{ ELEGIR3, ARRIBA }; return true;
    default: return false;
    }
}

void InputHandler::iniciar() { teclado.iniciarNcurses(); }
void InputHandler::cerrar() { teclado.cerrarNcurses(); }

// Lee todas las teclas pendientes del cuadro las pasa por la cola y devuelve los
// comandos resultantes al Game Engine
std::vector<Comando> InputHandler::leerComandos() {
    std::vector<int> teclas = leerTeclas();
    std::vector<Comando> cmds;
    for (size_t i = 0; i < teclas.size(); i++) {
        Comando c;
        if (mapa.traducir(teclas[i], c)) cmds.push_back(c);
    }
    return cmds;
}

// Lee todas las teclas pendientes del cuadro sin traducirlas: las pantallas de
// password y debug necesitan distinguir mayusculas, digitos y retroceso.
std::vector<int> InputHandler::leerTeclas() {
    int t;
    while ((t = teclado.leerTecla()) != NINGUNA)
        cola.guardar(t);
    std::vector<int> teclas;
    while ((t = cola.siguiente()) != NINGUNA)
        teclas.push_back(t);
    return teclas;
}

// Entity System 
// Agrega una entidad al final de los arreglos devuelve false si ya hay MAX_ENT
bool Entidades::agregar(int t, int v, int32_t x, int32_t y, int32_t vx, int32_t vy) {
    if (n >= MAX_ENT) return false;
    uint32_t i = n++;
    pos[2 * i] = prev[2 * i] = x;
    pos[2 * i + 1] = prev[2 * i + 1] = y;
    vel[2 * i] = vx;
    vel[2 * i + 1] = vy;
    vida[i] = v;
    estado[i] = 0;
    tipo[i] = t;
    espera[i] = 0;
    parpadeo[i] = 0;
    inmune[i] = 0;
    aturdido[i] = 0;
    desvio[i] = 0;
    desvioVel[2 * i] = desvioVel[2 * i + 1] = 0;
    bombaEspera[i] = 0;
    fase[i] = 0;
    aux[i] = 0;
    obj[2 * i] = obj[2 * i + 1] = 0;
    return true;
}

// Borra la entidad i copiando la ultima sobre ella y bajando la cantidad (sin huecos)
void Entidades::eliminar(uint32_t i) {
    uint32_t u = n - 1;
    if (i != u) {
        pos[2 * i] = pos[2 * u];
        pos[2 * i + 1] = pos[2 * u + 1];
        vel[2 * i] = vel[2 * u];
        vel[2 * i + 1] = vel[2 * u + 1];
        prev[2 * i] = prev[2 * u];
        prev[2 * i + 1] = prev[2 * u + 1];
        vida[i] = vida[u];
        estado[i] = estado[u];
        tipo[i] = tipo[u];
        espera[i] = espera[u];
        parpadeo[i] = parpadeo[u];
        inmune[i] = inmune[u];
        aturdido[i] = aturdido[u];
        desvio[i] = desvio[u];
        desvioVel[2 * i] = desvioVel[2 * u];
        desvioVel[2 * i + 1] = desvioVel[2 * u + 1];
        bombaEspera[i] = bombaEspera[u];
        fase[i] = fase[u];
        aux[i] = aux[u];
        obj[2 * i] = obj[2 * u];
        obj[2 * i + 1] = obj[2 * u + 1];
    }
    n--;
}

// Deja al jugador en la celda dada con vida completa y sin ataque ni invulnerabilidad
void Jugador::reiniciar(int cx, int cy) {
    pos[0] = prev[0] = aFijo(cx);
    pos[1] = prev[1] = aFijo(cy);
    vel[0] = vel[1] = 0;
    vida = VIDA_JUGADOR;
    vidaMax = VIDA_JUGADOR;
    inmuneCuadros = INMUNE_JUGADOR;
    esperaGolpe = GOLPE_ESPERA;
    alcanceExtra = 0;
    vidaInfinita = false;
    inmune = espera = golpe = 0;
    mira = ABAJO;
    dirGolpe = ABAJO;
    quiereX = quiereY = mantenerX = mantenerY = 0;
    quiereAtacar = false;
    ataqueIniciado = false;
    danoSufrido = false;
}

// Copia al jugador los valores que modifican las mejoras. Si el nucleo reforzado
// subio la vida maxima, el punto extra tambien se cura en el momento.
void Jugador::aplicarMejoras(const EfectosMejoras& fx) {
    if (fx.vidaMax > vidaMax) vida += fx.vidaMax - vidaMax;
    vidaMax = fx.vidaMax;
    if (vida > vidaMax) vida = vidaMax;
    esperaGolpe = fx.esperaGolpe;
    inmuneCuadros = fx.inmuneCuadros;
    alcanceExtra = fx.alcanceExtra;
}

// Guarda lo que el jugador quiere hacer este cuadro (direccion de movimiento y/o ataque)
void Jugador::leerComandos(const std::vector<Comando>& cmds) {
    quiereX = quiereY = 0;
    quiereAtacar = false;
    for (size_t i = 0; i < cmds.size(); i++) {
        const Comando& c = cmds[i];
        if (c.accion == ATACAR) {
            quiereAtacar = true;
        }
        else if (c.accion == MOVER) {
            mira = c.dir;
            if (c.dir == IZQUIERDA) quiereX = -1;
            else if (c.dir == DERECHA) quiereX = 1;
            else if (c.dir == ARRIBA) quiereY = -1;
            else quiereY = 1;
        }
    }
}

// Un cuadro del jugador: baja los contadores, fija la velocidad segun la direccion
// (se mantiene MANTENER_TECLA cuadros tras soltar), guarda la posicion anterior
// mueve con mover_entidades() y si ya paso la espera inicia el ataque
void Jugador::actualizar() {
    ataqueIniciado = false;
    if (inmune > 0) inmune--;
    if (espera > 0) espera--;
    if (golpe > 0) golpe--;

    if (quiereX != 0) {
        vel[0] = quiereX * VEL_JUG_X;
        mantenerX = MANTENER_TECLA;
    }
    else {
        if (mantenerX > 0) mantenerX--;
        if (mantenerX == 0) vel[0] = 0;
    }
    if (quiereY != 0) {
        vel[1] = quiereY * VEL_JUG_Y;
        mantenerY = MANTENER_TECLA;
    }
    else {
        if (mantenerY > 0) mantenerY--;
        if (mantenerY == 0) vel[1] = 0;
    }

    prev[0] = pos[0];
    prev[1] = pos[1];
    mover_entidades(pos, vel, 2);

    if (quiereAtacar && espera == 0) {
        golpe = GOLPE_DURACION;
        dirGolpe = mira;
        espera = esperaGolpe;
        ataqueIniciado = true;
    }
    quiereAtacar = false;
}

// Resta 'dano' de vida y activa la invulnerabilidad (si no la tenia); devuelve true si la vida llego a 0
bool Jugador::recibirDano(int dano) {
    danoSufrido = false;
    if (vidaInfinita) return false;      // la vida infinita no es un numero: no se resta nada
    if (inmune > 0) return false;
    vida -= dano;
    inmune = inmuneCuadros;
    danoSufrido = true;
    return vida <= 0;
}

Rect Jugador::rect() const { return Rect{ aCelda(pos[0]), aCelda(pos[1]), 1, 1 }; }

// Zona de golpe: 3 celdas de ancho por 3 de profundidad delante del jugador segun hacia donde miro al atacar.
// La mejora de alcance estira la zona hacia adelante (alcanceExtra celdas).
Rect Jugador::zonaGolpe() const {
    int cx = aCelda(pos[0]), cy = aCelda(pos[1]);
    int r = alcanceExtra;
    switch (dirGolpe) {
    case ARRIBA: return Rect{ cx - 1, cy - 3 - r, 3, 3 + r };
    case ABAJO: return Rect{ cx - 1, cy + 1, 3, 3 + r };
    case IZQUIERDA: return Rect{ cx - 3 - r, cy - 1, 3 + r, 3 };
    default: return Rect{ cx + 1, cy - 1, 3 + r, 3 };
    }
}

// Auxiliares de la IA: limitar()recorta d al rango [-v, v]; signo() devuelve -1, 0 o 1
static int32_t limitar(int32_t d, int32_t v) { return d > v ? v : (d < -v ? -v : d); }
static int32_t signo(int32_t d) { return d > 0 ? 1 : (d < 0 ? -1 : 0); }

// Agrega un enemigo; los de ataque a distancia empiezan con una espera aleatoria antes del primer disparo.
bool Enemigos::agregar(Entidades& e, int tipo, int vida, int32_t x, int32_t y) {
    if (!e.agregar(tipo, vida, x, y, 0, 0)) return false;
    if (tipo != SOLDADO) e.espera[e.n - 1] = 20 + std::rand() % 40;
    return true;
}

//  - Herido o aturdido: se queda quieto
//  - Soldado: persigue al jugador
//  - Arquero: mantiene distancia y dispara en linea recta en la direccion cardinal
//    donde la diferencia con el jugador es mayor cuando esta alineado y en rango
//  - Mago: mantiene distancia y dispara un proyectil apuntando al jugador
//  - Si quedo trabado contra un obstaculo, rodea durante DESVIO_CUADROS cuadros
// 'disparar' es la funcion que entrega el Game Engine para crear proyectiles.
// 'nivel' solo escala la velocidad de desplazamiento (con tope en DifficultyScaler).
void Enemigos::actualizar(Entidades& e, const int32_t* jug, const FnDisparo& disparar, int nivel) {
    int32_t esc = 256 + std::min(nivel, 110) * 4;   // Historia 1x..1.94x, Purgatorio hasta 2.7x
    auto vel = [esc](int32_t base) { return (int32_t)((int64_t)base * esc / 256); };
    for (uint32_t i = 0; i < e.n; i++) {
        int32_t* p = &e.pos[2 * i];
        int32_t* v = &e.vel[2 * i];
        if (e.espera[i] > 0) e.espera[i]--;
        if (e.inmune[i] > 0) e.inmune[i]--;
        if (e.parpadeo[i] > 0) {
            e.parpadeo[i]--;
            e.estado[i] = HERIDO;
            v[0] = v[1] = 0;
            continue;
        }
        if (e.aturdido[i] > 0) {
            e.aturdido[i]--;
            e.estado[i] = HERIDO;
            v[0] = v[1] = 0;
            continue;
        }
        // Los jefes tienen su propia IA (Jefe, Copia, Mimico, Robot).
        if (esTipoJefe(e.tipo[i])) continue;
        
        int32_t ovx = v[0], ovy = v[1];
        bool trabado = (ovx != 0 || ovy != 0) && p[0] == e.prev[2 * i] && p[1] == e.prev[2 * i + 1];

        int32_t dx = jug[0] - p[0], dy = jug[1] - p[1];
        int adx = std::abs(dx) >> FP_BITS, ady = std::abs(dy) >> FP_BITS;
        int dist = std::max(adx, 2 * ady);

        if (e.tipo[i] == SOLDADO) {
            e.estado[i] = PERSEGUIR;
            v[0] = limitar(dx, vel(VEL_SOL_X));
            v[1] = limitar(dy, vel(VEL_SOL_Y));
        }
        else if (e.tipo[i] == ARQUERO) {
            bool horiz = std::abs(dx) >= std::abs(dy);
            if (horiz) {
                v[1] = limitar(dy, vel(VEL_ARQ_Y));
                if (adx > 14) v[0] = signo(dx) * vel(VEL_ARQ_X);
                else if (adx < 8) v[0] = -signo(dx) * vel(VEL_ARQ_X);
                else v[0] = 0;
            }
            else {
                v[0] = limitar(dx, vel(VEL_ARQ_X));
                if (ady > 7) v[1] = signo(dy) * vel(VEL_ARQ_Y);
                else if (ady < 3) v[1] = -signo(dy) * vel(VEL_ARQ_Y);
                else v[1] = 0;
            }
            e.estado[i] = (v[0] == 0 && v[1] == 0) ? DISPARAR : PERSEGUIR;

            bool alineado = horiz ? aCelda(p[1]) == aCelda(jug[1]) : aCelda(p[0]) == aCelda(jug[0]);
            bool enRango = horiz ? adx <= 28 : ady <= 14;
            if (e.espera[i] == 0 && alineado && enRango) {
                int32_t vx = 0, vy = 0;
                if (horiz) vx = signo(dx) * VEL_PROY_X;
                else vy = signo(dy) * VEL_PROY_Y;
                disparar(p[0], p[1], vx, vy);
                e.espera[i] = 90;
                e.estado[i] = DISPARAR;
            }
        }
        else {
            if (dist > 18) {
                v[0] = signo(dx) * vel(VEL_MAG_X);
                v[1] = signo(dy) * vel(VEL_MAG_Y);
            }
            else if (dist < 10) {
                v[0] = -signo(dx) * vel(VEL_MAG_X);
                v[1] = -signo(dy) * vel(VEL_MAG_Y);
            }
            else {
                v[0] = v[1] = 0;
            }
            e.estado[i] = (v[0] == 0 && v[1] == 0) ? DISPARAR : PERSEGUIR;

            if (e.espera[i] == 0 && dist <= 30) {
                int64_t m = std::max<int64_t>(std::abs(dx), 2 * (int64_t)std::abs(dy));
                if (m == 0) m = 1;
                int32_t vx = (int32_t)((int64_t)dx * VEL_PROY_X / m);
                int32_t vy = (int32_t)((int64_t)dy * VEL_PROY_X / m);
                disparar(p[0], p[1], vx, vy);
                e.espera[i] = 120;
                e.estado[i] = DISPARAR;
            }
        }

        if (e.desvio[i] > 0) {
            e.desvio[i]--;
            v[0] = e.desvioVel[2 * i];
            v[1] = e.desvioVel[2 * i + 1];
        }
        else if (trabado) {
            int s = (std::rand() & 1) ? 1 : -1;
            e.desvio[i] = DESVIO_CUADROS;
            if (std::abs(ovx) >= 2 * std::abs(ovy)) {
                e.desvioVel[2 * i] = 0;
                e.desvioVel[2 * i + 1] = s * std::max(std::abs(ovx) / 2, 1);
            }
            else {
                e.desvioVel[2 * i] = s * std::max(std::abs(ovy) * 2, 1);
                e.desvioVel[2 * i + 1] = 0;
            }
            v[0] = e.desvioVel[2 * i];
            v[1] = e.desvioVel[2 * i + 1];
        }
    }
}

// Guarda las posiciones actuales como anteriores y mueve TODOS los enemigos con una sola llamada a mover_entidades().
void Enemigos::mover(Entidades& e) {
    memcpy(e.prev, e.pos, sizeof(int32_t) * 2 * e.n);
    mover_entidades(e.pos, e.vel, 2 * e.n);
}

// Resta vida, activa parpadeo e inmunidad corta. Devuelve true si la vida llego a 0 (se elimina al final del cuadro).
// 'dano' viene de la mejora Golpe Pesado (1 por defecto).
bool Enemigos::recibirDano(Entidades& e, uint32_t i, int dano) {
    if (e.inmune[i] > 0 || e.vida[i] <= 0) return false;
    e.vida[i] -= dano;
    e.parpadeo[i] = PARPADEO_CUADROS;
    e.inmune[i] = INMUNE_ENEMIGO;
    e.estado[i] = HERIDO;
    return e.vida[i] <= 0;
}

// Detiene al enemigo durante 'cuadros' cuadros (despues de tocar al jugador).
void Enemigos::aturdir(Entidades& e, uint32_t i, int cuadros) {
    e.aturdido[i] = cuadros;
    e.vel[2 * i] = e.vel[2 * i + 1] = 0;
}

// Crea un proyectil en la posicion del enemigo que disparo, con la velocidad dada.
// Devuelve false si el arreglo ya esta lleno (en ese caso tampoco suena el disparo).
bool Proyectiles::crear(Entidades& p, int32_t x, int32_t y, int32_t vx, int32_t vy) {
    return p.agregar(0, 1, x, y, vx, vy);
}

// Avanza todos los proyectiles en linea recta con una sola llamada a mover_entidades().
void Proyectiles::mover(Entidades& p) {
    memcpy(p.prev, p.pos, sizeof(int32_t) * 2 * p.n);
    mover_entidades(p.pos, p.vel, 2 * p.n);
}

// Jefe
// Crea al jefe con vida alta y sus temporizadores iniciales. El Game Engine lo
// coloca en el arreglo de enemigos para reutilizar colisiones y dano.
bool Jefe::agregar(Entidades& e, int32_t x, int32_t y) {
    if (!e.agregar(JEFE, VIDA_JEFE, x, y, 0, 0)) return false;
    uint32_t i = e.n - 1;
    e.espera[i] = 60;              // margen antes de la primera lluvia
    e.bombaEspera[i] = 150;        // primera bomba un poco despues
    return true;
}

// Dispara una flecha hacia un punto; se usa la misma normalizacion entera que el
// mago para no depender de punto flotante.
static void dispararHacia(const FnDisparo& disparar, int32_t ox, int32_t oy, int32_t tx, int32_t ty) {
    int64_t dx = (int64_t)tx - ox, dy = (int64_t)ty - oy;
    int64_t m = std::max<int64_t>(std::abs(dx), 2 * std::abs(dy));
    if (m == 0) return;
    int32_t vx = (int32_t)(dx * VEL_PROY_X / m);
    int32_t vy = (int32_t)(dy * VEL_PROY_X / m);
    disparar(ox, oy, vx, vy);
}

// IA del jefe: mantiene la distancia, se desplaza lateralmente y alterna entre
// lluvias de flechas dirigidas y bombas con aviso. Los temporizadores se reducen
// en Enemigos::actualizar() antes de llegar aqui.
void Jefe::actualizar(Entidades& e, const int32_t* jug, const FnDisparo& disparar, const FnBomba& bomba) {
    for (uint32_t i = 0; i < e.n; i++) {
        if (e.tipo[i] != JEFE) continue;
        int32_t* p = &e.pos[2 * i];
        int32_t* v = &e.vel[2 * i];
        if (e.parpadeo[i] > 0 || e.aturdido[i] > 0) {
            v[0] = v[1] = 0;
            continue;
        }

        if (e.bombaEspera[i] > 0) e.bombaEspera[i]--;

        int32_t dx = jug[0] - p[0], dy = jug[1] - p[1];
        int adx = std::abs(dx) >> FP_BITS, ady = std::abs(dy) >> FP_BITS;
        int dist = std::max(adx, 2 * ady);
        bool horiz = std::abs(dx) >= std::abs(dy);

        // Mantiene una distancia de combate: se acerca si esta lejos, retrocede
        // si el jugador se le encima y strafea cuando esta en rango.
        if (dist > 16) {
            v[0] = signo(dx) * VEL_JEFE_X;
            v[1] = signo(dy) * VEL_JEFE_Y;
        }
        else if (dist < 9) {
            v[0] = -signo(dx) * VEL_JEFE_X;
            v[1] = -signo(dy) * VEL_JEFE_Y;
        }
        else {
            int s = ((e.espera[i] / 20) % 2 == 0) ? 1 : -1;
            if (horiz) { v[0] = 0; v[1] = s * VEL_JEFE_Y; }
            else { v[0] = s * VEL_JEFE_X; v[1] = 0; }
        }

        if (e.espera[i] == 0) {
            // Lluvia de 3 flechas apuntadas al jugador, con dispersion perpendicular.
            const int offs[JEFE_FLECHAS] = { -2, 0, 2 };
            int32_t ox = p[0] + aFijo(1), oy = p[1] + aFijo(1);
            for (int k = 0; k < JEFE_FLECHAS; k++) {
                int32_t tx = jug[0], ty = jug[1];
                if (horiz) ty += offs[k] * aFijo(1);
                else tx += offs[k] * aFijo(1);
                dispararHacia(disparar, ox, oy, tx, ty);
            }
            e.espera[i] = JEFE_ESPERA_DISPARO;
        }

        if (e.bombaEspera[i] == 0) {
            bomba();
            e.bombaEspera[i] = JEFE_ESPERA_BOMBA;
        }
    }
}

// SERPIENTE
// El cuerpo es el historial de celdas de la cabeza: al avanzar una celda, cada
// segmento hereda la celda del anterior. Nunca hay dos segmentos en la misma celda
// (el movimiento rechaza entrar al propio cuerpo), asi que el dibujo y las
// colisiones siempre son consistentes.
void SerpienteJefe::reiniciar(int32_t x, int32_t y, int dir0) {
    activa = true;
    vida = vidaMax = VIDA_SERPIENTE;
    largo = SERPIENTE_LARGO;
    dir = dir0;
    paso = SERPIENTE_PASO;
    espera = SERPIENTE_PASO;
    parpadeo = inmune = 0;
    celdas = largo;
    int dx = (dir == IZQUIERDA) ? -1 : 1;
    for (int k = 0; k < celdas; k++) {
        int cx = x + dx * k;
        if (cx < 1) cx = 1;
        if (cx > ARENA_W - 2) cx = ARENA_W - 2;
        cuerpo[k][0] = cx;
        cuerpo[k][1] = y;
    }
}

// True si la celda esta libre para la cabeza. La cola se libera al mismo tiempo
// que la cabeza avanza, por eso entrar en la ultima celda del cuerpo es valido,
// salvo cuando el cuerpo esta creciendo: ahi la cola se queda y habria solape.
static bool celdaLibreSerpiente(const Arena& arena, int x, int y,
                                const int32_t cuerpo[][2], int celdas, bool creciendo) {
    if (arena.esPared(x, y)) return false;
    for (int k = 0; k < celdas; k++) {
        if (cuerpo[k][0] == x && cuerpo[k][1] == y)
            return k == celdas - 1 && !creciendo;
    }
    return true;
}

void SerpienteJefe::actualizar(const Arena& arena, const int32_t* jug) {
    if (!activa) return;
    if (parpadeo > 0) parpadeo--;
    if (inmune > 0) inmune--;

    // Cuanto mas herida, mas larga y mas rapida: el encuentro se vuelve mas dificil.
    int deseado = SERPIENTE_LARGO + (vidaMax - vida) / 6;
    if (deseado > SERPIENTE_LARGO_MAX) deseado = SERPIENTE_LARGO_MAX;
    if (deseado > largo) largo = deseado;
    paso = SERPIENTE_PASO - (vidaMax - vida) / 8;
    if (paso < SERPIENTE_PASO_MIN) paso = SERPIENTE_PASO_MIN;

    if (--espera > 0) return;
    espera = paso;

    int hx = cuerpo[0][0], hy = cuerpo[0][1];
    int px = aCelda(jug[0]), py = aCelda(jug[1]);
    int dx = px - hx, dy = py - hy;

    // Orden de preferencia: acercarse por el eje dominante, luego por el otro y
    // por ultimo las direcciones que alejan. Se prueba cada una y se usa la
    // primera celda valida; si ninguna lo es, la serpiente espera un turno.
    Dir cand[4];
    int nc = 0;
    if (std::abs(dx) >= std::abs(dy)) {
        cand[nc++] = dx >= 0 ? DERECHA : IZQUIERDA;
        cand[nc++] = dy >= 0 ? ABAJO : ARRIBA;
        cand[nc++] = dy >= 0 ? ARRIBA : ABAJO;
        cand[nc++] = dx >= 0 ? IZQUIERDA : DERECHA;
    }
    else {
        cand[nc++] = dy >= 0 ? ABAJO : ARRIBA;
        cand[nc++] = dx >= 0 ? DERECHA : IZQUIERDA;
        cand[nc++] = dx >= 0 ? IZQUIERDA : DERECHA;
        cand[nc++] = dy >= 0 ? ARRIBA : ABAJO;
    }
    // Un giro al azar hace que el cuerpo rodee y no solo persiga en linea recta.
    if (std::rand() % 100 < 12) {
        int a = std::rand() % nc, b = std::rand() % nc;
        std::swap(cand[a], cand[b]);
    }

    bool creciendo = (largo > celdas);
    int nx = hx, ny = hy;
    for (int k = 0; k < nc; k++) {
        int tx = hx, ty = hy;
        if (cand[k] == ARRIBA) ty--;
        else if (cand[k] == ABAJO) ty++;
        else if (cand[k] == IZQUIERDA) tx--;
        else tx++;
        if (!celdaLibreSerpiente(arena, tx, ty, cuerpo, celdas, creciendo)) continue;
        nx = tx; ny = ty; dir = cand[k];
        break;
    }
    if (nx == hx && ny == hy) return;

    int maxCeldas = std::min(largo, SERPIENTE_HISTORIAL);
    int usar = std::min(celdas, maxCeldas - 1);
    if (usar < 1) usar = 1;
    for (int k = usar; k > 0; k--) {
        cuerpo[k][0] = cuerpo[k - 1][0];
        cuerpo[k][1] = cuerpo[k - 1][1];
    }
    cuerpo[0][0] = nx;
    cuerpo[0][1] = ny;
    if (celdas < maxCeldas) celdas++;
}

void SerpienteJefe::rects(Rect* out, int& n) const {
    n = 0;
    if (!activa) return;
    for (int k = 0; k < celdas && n < SERPIENTE_HISTORIAL; k++)
        out[n++] = Rect{ cuerpo[k][0], cuerpo[k][1], 1, 1 };
}

// LA COPIA
// Persigue con la velocidad del jugador (un poco menor), telegrafia y embiste con
// la espada. La identidad del jefe es imitar el movimiento y el ataque del jugador.
bool Copia::agregar(Entidades& e, int32_t x, int32_t y) {
    if (!e.agregar(COPIA, VIDA_COPIA, x, y, 0, 0)) return false;
    uint32_t i = e.n - 1;
    e.espera[i] = COPIA_ESPERA_EMBESTIDA;
    e.fase[i] = 0;
    e.aux[i] = 0;
    return true;
}

void Copia::actualizar(Entidades& e, const int32_t* jug) {
    for (uint32_t i = 0; i < e.n; i++) {
        if (e.tipo[i] != COPIA) continue;
        int32_t* p = &e.pos[2 * i];
        int32_t* v = &e.vel[2 * i];
        if (e.parpadeo[i] > 0 || e.aturdido[i] > 0) { v[0] = v[1] = 0; continue; }

        if (e.aux[i] > 0) {
            // Embestida en curso: conserva la velocidad fijada al empezar.
            e.aux[i]--;
            if (e.aux[i] == 0) e.espera[i] = COPIA_ESPERA_EMBESTIDA;
            continue;
        }
        if (e.fase[i] > 0) {
            // Aviso antes de embestir (igual que el jugador prepara el golpe).
            e.fase[i]--;
            v[0] = v[1] = 0;
            if (e.fase[i] == 0) {
                e.aux[i] = COPIA_EMBESTIDA;
                int32_t dx = jug[0] - p[0], dy = jug[1] - p[1];
                int64_t m = std::max<int64_t>(std::abs(dx), 2 * (int64_t)std::abs(dy));
                if (m == 0) m = 1;
                e.vel[2 * i] = (int32_t)((int64_t)dx * VEL_COPIA_X / m);
                e.vel[2 * i + 1] = (int32_t)((int64_t)dy * VEL_COPIA_X / m);
            }
            continue;
        }

        int32_t dx = jug[0] - p[0], dy = jug[1] - p[1];
        int adx = std::abs(dx) >> FP_BITS, ady = std::abs(dy) >> FP_BITS;
        int dist = std::max(adx, 2 * ady);
        v[0] = limitar(dx, VEL_COPIA_X * 3 / 4);
        v[1] = limitar(dy, VEL_COPIA_Y * 3 / 4);
        if (dist <= 5 && e.espera[i] == 0) {
            e.fase[i] = 14;
            v[0] = v[1] = 0;
        }
    }
}

// EL MAGO MIMICO
// Una entidad real (estado 1) y varias copias (estado 0) con el mismo tipo, sprite
// y color. Solo el real puede matar al jefe; golpear una copia tiene un costo.
bool Mimico::agregar(Entidades& e, int32_t x, int32_t y) {
    if (!e.agregar(MIMICO, VIDA_MIMICO, x, y, 0, 0)) return false;
    uint32_t i = e.n - 1;
    e.aux[i] = 1;                    // 1 = mago real (aux no lo toca la IA generica)
    e.fase[i] = MIMICO_CLONA;
    e.espera[i] = 80;
    return true;
}

// Elige una celda libre al azar lejos del jugador para una copia nueva.
static void celdaCopia(const Arena& arena, const Entidades& e, const int32_t* jug, int& cx, int& cy) {
    for (int intento = 0; intento < 200; intento++) {
        int x = 2 + std::rand() % (ARENA_W - 4);
        int y = 2 + std::rand() % (ARENA_H - 4);
        if (arena.esPared(x, y)) continue;
        if (std::max(std::abs(x - aCelda(jug[0])), 2 * std::abs(y - aCelda(jug[1]))) < 6) continue;
        bool ocupada = false;
        for (uint32_t i = 0; i < e.n; i++)
            if (e.tipo[i] == MIMICO && aCelda(e.pos[2 * i]) == x && aCelda(e.pos[2 * i + 1]) == y)
                ocupada = true;
        if (ocupada) continue;
        cx = x; cy = y;
        return;
    }
    cx = 2 + std::rand() % (ARENA_W - 4);
    cy = 2 + std::rand() % (ARENA_H - 4);
    arena.libreCerca(cx, cy);
}

// Crea las copias que falten, alrededor de la posicion del mago real. Se llama al
// empezar el encuentro y cada MIMICO_CLONA cuadros.
void Mimico::clonar(Entidades& e, const Arena& arena) {
    int realI = -1;
    int copias = 0;
    for (uint32_t i = 0; i < e.n; i++) {
        if (e.tipo[i] != MIMICO) continue;
        if (e.aux[i] == 1) realI = (int)i;
        else if (e.vida[i] > 0) copias++;
    }
    if (realI < 0) return;
    int32_t jug[2] = { e.pos[2 * realI], e.pos[2 * realI + 1] };
    for (int k = copias; k < MIMICO_COPIAS; k++) {
        int cx, cy;
        celdaCopia(arena, e, jug, cx, cy);
        if (!e.agregar(MIMICO, 1, aFijo(cx), aFijo(cy), 0, 0)) return;
        uint32_t i = e.n - 1;
        e.aux[i] = 0;                       // 0 = copia descartable
        e.espera[i] = 90 + std::rand() % 60;
        e.fase[i] = 0;
    }
}

void Mimico::actualizar(Entidades& e, const Arena& arena, const int32_t* jug, const FnDisparo& disparar) {
    bool hayReal = false;
    for (uint32_t i = 0; i < e.n; i++)
        if (e.tipo[i] == MIMICO && e.aux[i] == 1 && e.vida[i] > 0) hayReal = true;
    if (!hayReal) return;

    for (uint32_t i = 0; i < e.n; i++) {
        if (e.tipo[i] != MIMICO) continue;
        int32_t* p = &e.pos[2 * i];
        int32_t* v = &e.vel[2 * i];
        if (e.parpadeo[i] > 0 || e.aturdido[i] > 0) { v[0] = v[1] = 0; continue; }

        bool real = (e.aux[i] == 1);
        int32_t dx = jug[0] - p[0], dy = jug[1] - p[1];
        int adx = std::abs(dx) >> FP_BITS, ady = std::abs(dy) >> FP_BITS;
        int dist = std::max(adx, 2 * ady);

        if (real) {
            // El real mantiene la distancia de un mago y strafea: es la pista sutil.
            if (dist > 16) { v[0] = signo(dx) * VEL_MIMICO_X; v[1] = signo(dy) * VEL_MIMICO_Y; }
            else if (dist < 9) { v[0] = -signo(dx) * VEL_MIMICO_X; v[1] = -signo(dy) * VEL_MIMICO_Y; }
            else { v[0] = 0; v[1] = signo(dy) * VEL_MIMICO_Y; }

            if (--e.fase[i] <= 0) {
                e.fase[i] = MIMICO_CLONA;
                Mimico::clonar(e, arena);
            }
            // Un parpadeo de un solo cuadro delata al verdadero de vez en cuando.
            if (e.fase[i] % MIMICO_PISTA == 1) e.parpadeo[i] = 1;
        }
        else {
            // Las copias persiguen de frente: su patron no es el del real.
            v[0] = (dist > 2) ? signo(dx) * VEL_MIMICO_X : 0;
            v[1] = (dist > 2) ? signo(dy) * VEL_MIMICO_Y : 0;
        }

        if (e.espera[i] == 0 && dist <= 30) {
            int64_t m = std::max<int64_t>(std::abs(dx), 2 * (int64_t)std::abs(dy));
            if (m == 0) m = 1;
            int32_t vx = (int32_t)((int64_t)dx * VEL_PROY_X / m);
            int32_t vy = (int32_t)((int64_t)dy * VEL_PROY_X / m);
            disparar(p[0], p[1], vx, vy);
            e.espera[i] = real ? 100 : 150;
        }
    }
}

// EL ROBOT QUE SE TELETRANSPORTA
// Avisa con una marca parpadeante, desaparece y reaparece en el aviso, donde
// dispara una cruz de proyectiles. La recarga evita un salto constante.
bool Robot::agregar(Entidades& e, int32_t x, int32_t y) {
    if (!e.agregar(ROBOT, VIDA_ROBOT, x, y, 0, 0)) return false;
    uint32_t i = e.n - 1;
    e.espera[i] = ROBOT_DISPARO;
    e.fase[i] = 0;                 // cuenta atras del aviso
    e.aux[i] = ROBOT_RECARGA;      // recarga del teletransporte
    return true;
}

// Celda libre valida para reaparecer: nunca fuera de la arena ni sobre una pared.
static void celdaTeleporte(const Arena& arena, const int32_t* jug, int& cx, int& cy) {
    int px = aCelda(jug[0]), py = aCelda(jug[1]);
    for (int intento = 0; intento < 200; intento++) {
        int x = 2 + std::rand() % (ARENA_W - 4);
        int y = 2 + std::rand() % (ARENA_H - 4);
        if (arena.esPared(x, y) || arena.esPared(x + 1, y)) continue;
        if (std::max(std::abs(x - px), 2 * std::abs(y - py)) < 7) continue;
        cx = x; cy = y;
        return;
    }
    cx = ARENA_W / 2; cy = 2;
    arena.libreCerca(cx, cy);
}

void Robot::actualizar(Entidades& e, Entidades& avisos, const Arena& arena,
                       const int32_t* jug, const FnDisparo& disparar) {
    for (uint32_t i = 0; i < e.n; i++) {
        if (e.tipo[i] != ROBOT) continue;
        int32_t* p = &e.pos[2 * i];
        int32_t* v = &e.vel[2 * i];
        if (e.parpadeo[i] > 0 || e.aturdido[i] > 0) { v[0] = v[1] = 0; continue; }

        if (e.fase[i] > 0) {
            // Aviso en curso: el robot se queda quieto (y vulnerable) hasta reaparecer.
            v[0] = v[1] = 0;
            if (--e.fase[i] == 0) {
                p[0] = e.prev[2 * i] = e.obj[2 * i];
                p[1] = e.prev[2 * i + 1] = e.obj[2 * i + 1];
                // Cruz de disparos desde la nueva posicion, hacia donde este el jugador.
                const int32_t ejes[2] = { VEL_PROY_X, VEL_PROY_Y };
                dispararHacia(disparar, p[0], p[1], jug[0], jug[1]);
                disparar(p[0], p[1], ejes[0], 0);
                disparar(p[0], p[1], -ejes[0], 0);
                disparar(p[0], p[1], 0, ejes[1]);
                disparar(p[0], p[1], 0, -ejes[1]);
                e.espera[i] = ROBOT_DISPARO;
            }
            continue;
        }

        if (e.aux[i] > 0) e.aux[i]--;
        if (e.aux[i] == 0) {
            int cx, cy;
            celdaTeleporte(arena, jug, cx, cy);
            e.obj[2 * i] = aFijo(cx);
            e.obj[2 * i + 1] = aFijo(cy);
            e.fase[i] = ROBOT_AVISO;
            e.aux[i] = ROBOT_RECARGA;
            if (avisos.n < (uint32_t)MAX_AVISOS &&
                avisos.agregar(0, 1, aFijo(cx), aFijo(cy), 0, 0))
                avisos.espera[avisos.n - 1] = ROBOT_AVISO;
            v[0] = v[1] = 0;
            continue;
        }

        // Entre saltos se desplaza de lado y dispara apuntado.
        int32_t dx = jug[0] - p[0], dy = jug[1] - p[1];
        if (std::abs(dx) >= std::abs(dy)) { v[0] = 0; v[1] = signo(dy) * VEL_ROBOT_Y; }
        else { v[0] = signo(dx) * VEL_ROBOT_X; v[1] = 0; }

        if (e.espera[i] == 0) {
            dispararHacia(disparar, p[0], p[1], jug[0], jug[1]);
            e.espera[i] = ROBOT_DISPARO;
        }
    }
}

// Tienda de mejoras 
// Empieza una partida nueva sin mejoras compradas ni ofertas pendientes.
void TiendaMejoras::reiniciar() {
    abierta = false;
    ofertas.clear();
    for (int i = 0; i < M_TOTAL; i++) adquiridas[i] = false;
}

// Arma la oferta de la visita: hasta 3 mejoras al azar entre las no adquiridas.
// Devuelve false (y no abre) si ya se compraron todas.
bool TiendaMejoras::abrir() {
    ofertas.clear();
    int libres[M_TOTAL];
    int n = 0;
    for (int i = 0; i < M_TOTAL; i++)
        if (!adquiridas[i]) libres[n++] = i;
    if (n == 0) {
        abierta = false;
        return false;
    }
    for (int i = 0; i < n; i++) {
        int j = i + std::rand() % (n - i);
        std::swap(libres[i], libres[j]);
    }
    int k = std::min(3, n);
    for (int i = 0; i < k; i++) ofertas.push_back(libres[i]);
    abierta = true;
    return true;
}

// Aplica solo la primera eleccion valida de la visita: despues cierra la tienda,
// asi una misma tecla no puede comprar dos mejoras.
bool TiendaMejoras::elegir(int i, EfectosMejoras& fx) {
    if (!abierta || i < 0 || i >= (int)ofertas.size()) return false;
    int t = ofertas[i];
    if (adquiridas[t]) return false;
    adquiridas[t] = true;
    aplicarMejora(t, fx);
    abierta = false;
    return true;
}

// Efecto de cada mejora: siempre valores enteros y sin acumulacion entre partidas.
void TiendaMejoras::aplicarMejora(int tipo, EfectosMejoras& fx) {
    switch (tipo) {
    case M_NUCLEO:       fx.vidaMax++; break;
    case M_REFLEJOS:     fx.esperaGolpe = std::max(4, fx.esperaGolpe - 2); break;
    case M_GOLPE_FUERTE: fx.danoEspada++; break;
    case M_ALCANCE:      fx.alcanceExtra++; break;
    case M_FIREWALL:     fx.inmuneCuadros = 40; break;
    case M_EMPUJE:       fx.empujeCeldas = 6; break;
    case M_ATURDIR:      fx.aturdirCuadros = 45; break;
    case M_MEDICO:       fx.curacionCorazon = 2; break;
    case M_ESCUDO:
        fx.escudo = true;
        fx.escudoListo = true;
        fx.escudoTimer = 0;
        break;
    default: break;
    }
}

// Wave Manager 
// En la oleada n salen 2n-1 enemigos (1, 3, 5...), con tope de 60. El calculo se
// hace en 64 bits y se acota: la progresion es infinita, el arreglo de entidades no.
int DifficultyScaler::cantidad(long long oleada) const {
    if (oleada < 1) oleada = 1;
    if (oleada > WAVE_MAX) oleada = WAVE_MAX;
    int64_t n = 2LL * oleada - 1;
    if (n > 60) n = 60;
    return (int)n;
}

// Tipo del enemigo numero i de la oleada. Oleada 1: solo Soldado. Oleada 2: Soldado,
// Arquero y Mago. Desde la 3: uno de cada tres es de distancia. Cada 5 oleadas
// alterna el tipo de distancia y, desde la 9, los enemigos de linea no son todos
// Soldados: aparecen Magos sueltos para variar la composicion.
int DifficultyScaler::tipo(long long oleada, int i, bool purgatorio) const {
    if (purgatorio) {
        // Purgatorio: la variedad sube antes y mezcla mas los tipos de distancia.
        if (oleada >= 2 && i % 3 == 2)
            return (((oleada + i / 3) % 2) == 0) ? ARQUERO : MAGO;
        if (oleada >= 4 && i % 5 == 1) return MAGO;
        if (oleada >= 6 && i % 7 == 3) return ARQUERO;
        return SOLDADO;
    }
    if (oleada == 2) return i == 1 ? ARQUERO : (i == 2 ? MAGO : SOLDADO);   // 2da oleada: Soldado + Arquero + Mago
    if (oleada < 3 || i % 3 != 2) {
        // Oleadas altas: de vez en cuando la linea trae un Mago en lugar de Soldado.
        if (oleada >= 9 && i % 7 == 4) return MAGO;
        return SOLDADO;
    }
    int bloque = (oleada - 1) / 5;               // cambia cada 5 oleadas
    return (bloque % 2 == 0) ? ARQUERO : MAGO;
}

// Vida base 2 (Mago 3), mas 1 cada 5 oleadas. Se acota a VIDA_ENEMIGO_MAX para
// que un numero de oleada enorme no desborde ni haga la partida irresoluble.
static const int VIDA_ENEMIGO_MAX = 400;
static const int VIDA_ENEMIGO_MAX_PURG = 600;
int DifficultyScaler::vida(long long oleada, int tipo, bool purgatorio) const {
    if (oleada < 1) oleada = 1;
    if (oleada > WAVE_MAX) oleada = WAVE_MAX;
    int64_t base = (tipo == MAGO) ? 3 : 2;
    int64_t v = purgatorio ? base + ((oleada - 1) / 3) : base + ((oleada - 1) / 5);
    int tope = purgatorio ? VIDA_ENEMIGO_MAX_PURG : VIDA_ENEMIGO_MAX;
    if (v > tope) v = tope;
    return (int)v;
}

// Escala de velocidad: +4/256 por oleada hasta 1.75x. Asi la dificultad sube
// gradualmente en varios parametros a la vez (cantidad, vida, composicion, ritmo).
int32_t DifficultyScaler::velocidad(long long oleada) const {
    if (oleada < 1) oleada = 1;
    int64_t extra = std::min<int64_t>(oleada, 60) * 4;
    return (int32_t)(256 + extra);
}

// Elige una celda libre al azar y lejos del jugador (si no encuentra, usa la primera libre).
void EnemySpawner::elegirPunto(const Arena& arena, int jx, int jy, int& cx, int& cy) const {
    for (int intento = 0; intento < 300; intento++) {
        int x = 1 + std::rand() % (ARENA_W - 2);
        int y = 1 + std::rand() % (ARENA_H - 2);
        if (arena.esPared(x, y)) continue;
        if (std::max(std::abs(x - jx), 2 * std::abs(y - jy)) < 16) continue;
        cx = x;
        cy = y;
        return;
    }
    for (int y = 1; y < ARENA_H - 1; y++) {
        for (int x = 1; x < ARENA_W - 1; x++) {
            if (!arena.esPared(x, y)) {
                cx = x;
                cy = y;
                return;
            }
        }
    }
}

// Crea el enemigo en la celda indicada usando la funcion de agregar que dio el Game Engine.
bool EnemySpawner::crear(int tipo, int vida, int cx, int cy, const FnAgregar& agregar) const {
    return agregar(tipo, vida, aFijo(cx), aFijo(cy));
}

// Sube el numero de oleada y crea todos sus enemigos.
void WaveManager::lanzar(const Arena& arena, int jx, int jy, const FnAgregar& agregar) {
    contador.subir();
    long long o = contador.actualLL();
    int n = dificultad.cantidad(o);
    for (int i = 0; i < n; i++) {
        int t = dificultad.tipo(o, i, purgatorio);
        int cx = 1, cy = 1;
        spawner.elegirPunto(arena, jx, jy, cx, cy);
        spawner.crear(t, dificultad.vida(o, t, purgatorio), cx, cy, agregar);
    }
}

// Render System 
// Define los dibujos: @ jugador, S soldado, A arquero, M mago, - | * proyectiles, + golpe, <3 corazon.
void ASCIISpriteMgr::cargar() {
    jugador = Sprite{ "@", 1, 1 };
    soldado = Sprite{ "S", 1, 1 };
    arquero = Sprite{ "A", 1, 1 };
    mago = Sprite{ "M", 1, 1 };
    jefe = Sprite{ "BBBB", 2, 2 };
    copia = Sprite{ "@", 1, 1 };              // reflejo del jugador
    robot = Sprite{ "R", 1, 1 };
    corazonJuego = Sprite{ "\\|/" "-@-" "/|\\", 3, 3 };
    protH = Sprite{ "-", 1, 1 };
    protV = Sprite{ "|", 1, 1 };
    protM = Sprite{ "*", 1, 1 };
    golpe = Sprite{ "+", 1, 1 };
    marca = Sprite{ ".", 1, 1 };
    corazon = Sprite{ "<3", 2, 1 };
}

// Inicia los colores de ncurses (si la terminal los soporta). Con conPantalla=false no toca ncurses (modo bench).
void Renderer::iniciar(bool conPantalla) {
    sprites.cargar();
    pantalla = conPantalla;
    if (!pantalla) return;
    hayColor = has_colors();
    if (hayColor) {
        start_color();
        init_pair(C_ROJO, COLOR_RED, COLOR_BLACK);
        init_pair(C_VERDE, COLOR_GREEN, COLOR_BLACK);
        init_pair(C_AMARILLO, COLOR_YELLOW, COLOR_BLACK);
        init_pair(C_MAGENTA, COLOR_MAGENTA, COLOR_BLACK);
        init_pair(C_CIAN, COLOR_CYAN, COLOR_BLACK);
        init_pair(C_BLANCO, COLOR_WHITE, COLOR_BLACK);
        init_pair(C_AZUL, COLOR_BLUE, COLOR_BLACK);
    }
}

// Llena el buffer de espacios; todavia no toca la pantalla.
void Renderer::limpiar() {
    memset(buf, ' ', sizeof(buf));
    memset(col, C_BLANCO, sizeof(col));
    memset(inv, false, sizeof(inv));
    for (int y = 0; y < PANT_H; y++)
        for (int x = 0; x < PANT_W; x++)
            u8[y][x].clear();
}

// Mantiene la camara dentro del mapa y centrada en el jugador cuando se puede.
void Renderer::centrarCamara(int jugX, int jugY) {
    camX = jugX - VISTA_W / 2;
    camY = jugY - VISTA_H / 2;
    if (camX < 0) camX = 0;
    if (camX > ARENA_W - VISTA_W) camX = ARENA_W - VISTA_W;
    if (camY < 0) camY = 0;
    if (camY > ARENA_H - VISTA_H) camY = ARENA_H - VISTA_H;
}

// True si la celda de pantalla cae dentro del rectangulo visible de la arena.
bool Renderer::enVista(int sx, int sy) const {
    return sx >= ARENA_X && sx < ARENA_X + VISTA_W &&
           sy >= ARENA_Y && sy < ARENA_Y + VISTA_H;
}

// Capa 1: paredes de la arena. Con 'rojo' > 0 las paredes se funden de azul a
// rojo de forma gradual (cada celda cruza su umbral en un momento distinto, pero
// el resultado es determinista: no parpadea). Solo se dibuja la parte visible.
void Renderer::pintarArena(const Arena& arena, int rojo) {
    for (int fy = 0; fy < VISTA_H; fy++) {
        int y = camY + fy;
        for (int fx = 0; fx < VISTA_W; fx++) {
            int x = camX + fx;
            if (arena.esPared(x, y)) {
                int bx = ARENA_X + fx, by = ARENA_Y + fy;
                buf[by][bx] = '#';
                int umbral = (x * 37 + y * 53) % 100;
                col[by][bx] = (rojo > umbral) ? C_ROJO : C_AZUL;
            }
        }
    }
}

// Copia un sprite al buffer con la rutina copiar_sprite() y le pone su color.
// El sprite se recorta contra la vista de la camara para no pintar sobre el HUD.
void Renderer::pintarSprite(const Sprite& s, int cx, int cy, int color) {
    int sx = ARENA_X + cx - camX;
    int sy = ARENA_Y + cy - camY;
    int x0 = std::max(0, ARENA_X - sx);
    int y0 = std::max(0, ARENA_Y - sy);
    int x1 = std::min(s.ancho, ARENA_X + VISTA_W - sx);
    int y1 = std::min(s.alto, ARENA_Y + VISTA_H - sy);
    if (x1 <= x0 || y1 <= y0) return;

    int cw = x1 - x0, ch = y1 - y0;
    char tmp[64];
    for (int f = 0; f < ch; f++)
        for (int c = 0; c < cw; c++)
            tmp[f * cw + c] = s.datos[(f + y0) * s.ancho + (c + x0)];

    DatosSprite d;
    d.buffer = &buf[0][0];
    d.bufAncho = PANT_W;
    d.bufAlto = PANT_H;
    d.sprite = tmp;
    d.spAncho = cw;
    d.spAlto = ch;
    d.x = sx + x0;
    d.y = sy + y0;
    copiar_sprite(&d);
    for (int f = 0; f < ch; f++) {
        for (int c = 0; c < cw; c++) {
            if (tmp[f * cw + c] == ' ') continue;
            col[d.y + f][d.x + c] = (unsigned char)color;
        }
    }
}

// Escribe un caracter directo en una celda de la arena (muros, serpiente, avisos).
void Renderer::pintarCaracter(int cx, int cy, char ch, int color) {
    int bx = ARENA_X + cx - camX, by = ARENA_Y + cy - camY;
    if (!enVista(bx, by)) return;
    buf[by][bx] = ch;
    col[by][bx] = (unsigned char)color;
    inv[by][bx] = false;
    u8[by][bx].clear();
}

// Capa 2: zona de golpe (o la marca de hacia donde mira), corazones, enemigos (los
// heridos parpadean), proyectiles y por ultimo el jugador (parpadea si es invulnerable).
void Renderer::pintarEntidades(const Arena& arena, const Jugador& j, const Entidades& enemigos, const Entidades& proy, const Entidades& corazones) {
    int jx = aCelda(j.pos[0]), jy = aCelda(j.pos[1]);

    if (j.golpeActivo()) {
        Rect z = j.zonaGolpe();
        for (int fy = z.y; fy < z.y + z.alto; fy++)
            for (int fx = z.x; fx < z.x + z.ancho; fx++)
                if (!arena.esPared(fx, fy) && arena.lineaLibre(jx, jy, fx, fy))
                    pintarSprite(sprites.golpe, fx, fy, C_BLANCO);
    }
    else {
        int mx = jx, my = jy;
        if (j.mira == ARRIBA) my--;
        else if (j.mira == ABAJO) my++;
        else if (j.mira == IZQUIERDA) mx--;
        else mx++;
        if (!arena.esPared(mx, my)) pintarSprite(sprites.marca, mx, my, C_CIAN);
    }

    for (uint32_t i = 0; i < corazones.n; i++) {
        if (corazones.espera[i] < CORAZON_PARPADEA && (corazones.espera[i] / 5) % 2 == 1) continue;
        pintarSprite(sprites.corazon, aCelda(corazones.pos[2 * i]), aCelda(corazones.pos[2 * i + 1]), C_ROJO);
    }

    for (uint32_t i = 0; i < enemigos.n; i++) {
        if (!ASCIISpriteMgr::visible(enemigos.parpadeo[i])) continue;
        int cx = aCelda(enemigos.pos[2 * i]), cy = aCelda(enemigos.pos[2 * i + 1]);
        int t = enemigos.tipo[i];
        if (t == JEFE) pintarSprite(sprites.jefe, cx, cy, C_MAGENTA);
        else if (t == SOLDADO) pintarSprite(sprites.soldado, cx, cy, C_ROJO);
        else if (t == ARQUERO) pintarSprite(sprites.arquero, cx, cy, C_AMARILLO);
        else if (t == COPIA) pintarSprite(sprites.copia, cx, cy, C_ROJO);
        else if (t == ROBOT) pintarSprite(sprites.robot, cx, cy, C_CIAN);
        else if (t == CORAZON_JUEGO) pintarSprite(sprites.corazonJuego, cx - 1, cy - 1, C_ROJO);
        else pintarSprite(sprites.mago, cx, cy, C_MAGENTA);
    }

    for (uint32_t i = 0; i < proy.n; i++) {
        int cx = aCelda(proy.pos[2 * i]), cy = aCelda(proy.pos[2 * i + 1]);
        int32_t vx = proy.vel[2 * i], vy = proy.vel[2 * i + 1];
        const Sprite& s = (vy == 0) ? sprites.protH : (vx == 0 ? sprites.protV : sprites.protM);
        pintarSprite(s, cx, cy, C_CIAN);
    }

    if (j.inmune == 0 || (j.inmune / 3) % 2 == 0)
        pintarSprite(sprites.jugador, jx, jy, C_VERDE);
}

// Capa de bombas: 'o'/'O' parpadea durante el aviso y una X amarilla marca el
// radio de la explosion. Se dibuja despues de las entidades para que se distinga.
void Renderer::pintarBombas(const Entidades& bombas) {
    for (uint32_t i = 0; i < bombas.n; i++) {
        int cx = aCelda(bombas.pos[2 * i]), cy = aCelda(bombas.pos[2 * i + 1]);
        if (bombas.estado[i] == 0) {
            if (bombas.espera[i] > 15 && (bombas.espera[i] / 6) % 2 == 1) continue;
            int bx = ARENA_X + cx - camX, by = ARENA_Y + cy - camY;
            if (!enVista(bx, by)) continue;
            buf[by][bx] = bombas.espera[i] <= 15 ? 'O' : 'o';
            col[by][bx] = bombas.espera[i] <= 15 ? C_ROJO : C_AMARILLO;
            inv[by][bx] = false;
            u8[by][bx].clear();
        }
        else {
            for (int dy = -BOMBA_RADIO; dy <= BOMBA_RADIO; dy++) {
                for (int dx = -BOMBA_RADIO; dx <= BOMBA_RADIO; dx++) {
                    int bx = ARENA_X + cx + dx - camX, by = ARENA_Y + cy + dy - camY;
                    if (!enVista(bx, by)) continue;
                    buf[by][bx] = ((dx + dy) & 1) ? 'x' : 'X';
                    col[by][bx] = C_ROJO;
                    inv[by][bx] = false;
                    u8[by][bx].clear();
                }
            }
        }
    }
}

// Borra una zona del buffer a espacios blancos (fondo de la tienda y de los paneles).
void Renderer::limpiarZona(int x, int y, int ancho, int alto) {
    for (int f = 0; f < alto; f++) {
        int by = y + f;
        if (by < 0 || by >= PANT_H) continue;
        for (int c = 0; c < ancho; c++) {
            int bx = x + c;
            if (bx < 0 || bx >= PANT_W) continue;
            buf[by][bx] = ' ';
            col[by][bx] = C_BLANCO;
            inv[by][bx] = false;
            u8[by][bx].clear();
        }
    }
}

// Escribe texto en el buffer en (x, y), recortando lo que se salga de la pantalla.
void Renderer::texto(int x, int y, const std::string& s, int color) {
    if (y < 0 || y >= PANT_H) return;
    for (size_t i = 0; i < s.size(); i++) {
        int cx = x + (int)i;
        if (cx < 0 || cx >= PANT_W) continue;
        buf[y][cx] = s[i];
        col[y][cx] = (unsigned char)color;
        inv[y][cx] = false;
        u8[y][cx].clear();
    }
}

// Igual que texto(), centrado horizontalmente.
void Renderer::textoCentrado(int y, const std::string& s, int color) {
    texto((PANT_W - (int)s.size()) / 2, y, s, color);
}

// Cantidad de caracteres (no de bytes) de una cadena UTF-8.
int Renderer::anchoUTF8(const std::string& s) {
    int n = 0;
    for (size_t i = 0; i < s.size(); i++)
        if (((unsigned char)s[i] & 0xC0) != 0x80) n++;
    return n;
}

// Escribe una cadena UTF-8 guardando cada caracter completo en una celda, para que
// los caracteres de bloque del titulo no se partan byte por byte.
void Renderer::textoUTF8(int x, int y, const std::string& s, int color) {
    if (y < 0 || y >= PANT_H) return;
    int cx = x;
    for (size_t i = 0; i < s.size();) {
        unsigned char c = (unsigned char)s[i];
        int bytes = 1;
        if ((c & 0xE0) == 0xC0) bytes = 2;
        else if ((c & 0xF0) == 0xE0) bytes = 3;
        else if ((c & 0xF8) == 0xF0) bytes = 4;
        if (i + (size_t)bytes > s.size()) bytes = 1;
        if (cx >= 0 && cx < PANT_W) {
            buf[y][cx] = ' ';
            col[y][cx] = (unsigned char)color;
            inv[y][cx] = false;
            u8[y][cx] = s.substr(i, bytes);
        }
        i += bytes;
        cx++;
    }
}

void Renderer::textoUTF8Centrado(int y, const std::string& s, int color) {
    textoUTF8((PANT_W - anchoUTF8(s)) / 2, y, s, color);
}

// Marca una zona para dibujarla en video inverso (A_REVERSE).
void Renderer::resaltar(int x, int y, int ancho) {
    if (y < 0 || y >= PANT_H) return;
    for (int c = x; c < x + ancho; c++)
        if (c >= 0 && c < PANT_W) inv[y][c] = true;
}

// La terminal debe ser de al menos 80x24.
bool Renderer::terminalSuficiente() const { return LINES >= PANT_H && COLS >= PANT_W; }

// Copia el buffer a ncurses y llama a refresh() UNA sola vez por cuadro.
void Renderer::refrescar() {
    if (!pantalla) return;
    if (!terminalSuficiente()) {
        erase();
        mvprintw(0, 0, "Terminal muy pequena (%dx%d). Se necesita 80x24.", COLS, LINES);
        refresh();
        return;
    }
    for (int y = 0; y < PANT_H; y++) {
        for (int x = 0; x < PANT_W; x++) {
            int c = col[y][x];
            attr_t attr = inv[y][x] ? A_REVERSE : 0;
            if (hayColor) attr |= COLOR_PAIR(c) | (c == C_AZUL ? A_NORMAL : A_BOLD);
            else attr |= A_NORMAL;
            attrset(attr);
            if (!u8[y][x].empty()) mvaddstr(y, x, u8[y][x].c_str());
            else mvaddch(y, x, (chtype)(unsigned char)buf[y][x]);
        }
    }
    refresh();
}

// Cine del jefe final: cada linea se escribe centrada sobre una franja limpia para
// que el texto se lea aunque haya paredes o entidades detras.
void HUDManager::dialogo(Renderer& r, const std::vector<std::string>& lineas, int linea) {
    if (linea < 0 || linea >= (int)lineas.size()) return;
    int y = 10;
    r.limpiarZona(ARENA_X, y, VISTA_W, 3);
    r.textoCentrado(y, lineas[linea], C_BLANCO);
}

// Capa 3 (HUD): vida con corazones, oleada, enemigos que quedan, puntos, mapa y controles.
void HUDManager::dibujar(Renderer& r, const DatosHUD& d) {
    // Fila 0: barra de vida de ancho fijo y contadores de la partida.
    if (d.vidaInfinita) {
        r.texto(1, 0, "VIDA [ INFINITO ]", C_ROJO);
    }
    else {
        std::string v = "VIDA [";
        for (int i = 0; i < d.vidaMax; i++) v += (i < d.vida ? '#' : ' ');
        v += ']';
        r.texto(1, 0, v, C_ROJO);
    }
    std::string o = "OLEADA " + std::to_string(d.oleada) + "   ENEMIGOS " + std::to_string(d.enemigos) +
        "   PUNTOS " + std::to_string(d.puntaje);
    r.texto(PANT_W - (int)o.size() - 1, 0, o, C_AMARILLO);
    // Fila 1: mapa a la izquierda, modo en el centro y escudo a la derecha.
    r.texto(1, 1, std::string("Mapa: ") + d.mapa, C_CIAN);
    if (d.modoPurgatorio) r.textoCentrado(1, "PURGATORIO", C_MAGENTA);
    else r.textoCentrado(1, "HISTORIA", C_VERDE);
    if (d.escudo) {
        std::string s = d.escudoListo ? "ESCUDO LISTO"
            : "ESCUDO " + std::to_string((d.escudoTimer + 29) / 30) + "s";
        r.texto(PANT_W - (int)s.size() - 1, 1, s, d.escudoListo ? C_CIAN : C_BLANCO);
    }
    // Fila 2: barras de todos los jefes activos (hasta 3) o el aviso de oleada.
    if (d.nJefes > 0) {
        int seg = (d.nJefes == 1) ? 20 : (d.nJefes == 2 ? 10 : 6);
        std::string b;
        for (int i = 0; i < d.nJefes; i++) {
            if (i > 0) b += ' ';
            int llenos = d.jefes[i].vidaMax > 0
                ? (d.jefes[i].vida * seg + d.jefes[i].vidaMax - 1) / d.jefes[i].vidaMax : 0;
            if (llenos < 0) llenos = 0;
            if (llenos > seg) llenos = seg;
            if (d.jefes[i].nombre) b += std::string(d.jefes[i].nombre) + " ";
            b += "[";
            for (int k = 0; k < seg; k++) b += (k < llenos) ? '#' : '.';
            b += "]";
        }
        int x = (PANT_W - (int)b.size()) / 2;
        if (x < 0) x = 0;
        r.texto(x, 2, b, C_MAGENTA);
    }
    else if (d.esperando) {
        r.textoCentrado(2, "Preparate... oleada " + std::to_string(d.oleada + 1), C_CIAN);
    }
    r.textoCentrado(PANT_H - 1, "Mover: WASD/flechas   Atacar: ESPACIO   Pausa: P   Salir: Q", C_BLANCO);
}

// Pantalla de arranque estilo CRT: cinco lineas tecnicas que se completan de a
// poco con puntos suspensivos y un cursor que parpadea. Tras la ultima linea la
// pantalla queda limpia unos cuadros antes de pasar al menu.
void HUDManager::boot(Renderer& r, int cuadro) {
    static const char* prefijos[5] = {
        "MEM CHECK",
        "LOADING KERNEL",
        "MOUNTING /dev/arena",
        "INIT RENDER SYSTEM",
        "STARTING JUNE.EXE"
    };
    static const char* finales[5] = { "OK (640K)", "DONE", "OK", "OK", "" };
    const int FRAMES_LINEA = 16;
    const int TOTAL = 5 * FRAMES_LINEA;

    // Pausa final en pantalla limpia antes de pasar al menu.
    if (cuadro >= TOTAL) return;

    r.textoCentrado(3, "JUNE BIOS v1.0  (C) 2026", C_CIAN);
    r.textoCentrado(4, "----------------------------------------", C_AZUL);

    int ultima = 0;
    for (int i = 0; i < 5; i++) {
        int t = cuadro - i * FRAMES_LINEA;
        if (t < 0) break;
        ultima = i;
        int puntos = t / 3;
        if (puntos > 3) puntos = 3;
        std::string texto = prefijos[i];
        for (int p = 0; p < puntos; p++) texto += ".";
        bool listo = t >= 12;
        if (listo && finales[i][0]) texto += std::string(" ") + finales[i];
        int x = (PANT_W - (int)texto.size()) / 2;
        r.texto(x, 7 + i, texto, C_BLANCO);
        if (listo && finales[i][0])
            r.texto(x + (int)std::string(prefijos[i]).size() + 4, 7 + i,
                finales[i], C_VERDE);
    }

    // Cursor al final de la ultima linea visible.
    std::string ultimo = prefijos[ultima];
    int tUltimo = cuadro - ultima * FRAMES_LINEA;
    int puntos = tUltimo / 3;
    if (puntos > 3) puntos = 3;
    for (int p = 0; p < puntos; p++) ultimo += ".";
    if (tUltimo >= 12 && finales[ultima][0]) ultimo += std::string(" ") + finales[ultima];
    if ((cuadro / 8) % 2 == 0)
        r.texto((PANT_W - (int)ultimo.size()) / 2 + (int)ultimo.size(), 7 + ultima, "_", C_VERDE);
}

// Menu principal: titulo leido desde el archivo de texto (dibujado tal cual y
// centrado) y seis opciones navegables con flechas. La seleccion va en inverso.
void HUDManager::menu(Renderer& r, const std::vector<std::string>& titulo, int seleccion) {
    if (titulo.empty()) {
        r.textoCentrado(3, "No se pudo cargar ASSETS/TITLE.txt", C_ROJO);
    }
    else {
        int filas = (int)titulo.size();
        if (filas > 12) filas = 12;
        for (int i = 0; i < filas; i++)
            r.textoUTF8Centrado(i, titulo[i], C_BLANCO);
    }

    static const char* opciones[6] = {
        "MODO HISTORIA", "MODO PURGATORIO", "Opciones", "Creditos", "PASSWORD", "Salir"
    };
    static const char* ayudas[6] = {
        "Campana: vence a los 6 jefes y completa la historia",
        "Supervivencia sin fin: oleadas y jefes cada vez mas duros",
        "Ajustar el volumen del juego",
        "Conoce al equipo detras de June",
        "Codigo secreto: desbloquea modos ocultos",
        ""
    };
    static const int colores[6] = { C_VERDE, C_MAGENTA, C_BLANCO, C_BLANCO, C_AMARILLO, C_BLANCO };
    for (int i = 0; i < 6; i++) {
        std::string linea = "  " + std::string(opciones[i]) + "  ";
        int x = (PANT_W - (int)linea.size()) / 2;
        r.texto(x, 12 + i, linea, colores[i]);
        if (i == seleccion) r.resaltar(x, 12 + i, (int)linea.size());
    }
    if (seleccion >= 0 && seleccion < 6 && ayudas[seleccion][0])
        r.textoCentrado(19, ayudas[seleccion], C_CIAN);
    r.textoCentrado(22, "Flechas: mover   ENTER: elegir   Q: salir", C_CIAN);
}

// Pantalla retro de password: marco de doble linea, terminal oscura, campo de
// entrada visible y cursor parpadeante. Acentos en ASCII para conservar el estilo.
void HUDManager::password(Renderer& r, const std::string& entrada, const std::string& error, int cuadro) {
    const int W = 60, H = 13;
    int x = (PANT_W - W) / 2, y = 4;
    r.limpiarZona(x, y, W, H);
    std::string borde = "+" + std::string(W - 2, '=') + "+";
    r.texto(x, y, borde, C_AZUL);
    r.texto(x, y + H - 1, borde, C_AZUL);
    for (int f = 1; f < H - 1; f++) {
        r.texto(x, y + f, "||", C_AZUL);
        r.texto(x + W - 2, y + f, "||", C_AZUL);
    }
    r.textoCentrado(1, "THE LEGEND OF JUNE", C_CIAN);
    r.textoCentrado(2, "ACCESS CODE TERMINAL", C_MAGENTA);
    r.textoCentrado(y + 2, "[ PASSWORD ]", C_AMARILLO);
    r.textoCentrado(y + 3, "Introduce el codigo secreto y pulsa ENTER", C_BLANCO);

    std::string contenido = entrada;
    if ((cuadro / 15) % 2 == 0) contenido += "_";
    std::string campo = "[ " + contenido;
    for (int i = (int)contenido.size(); i < MAX_PASSWORD; i++) campo += ' ';
    campo += " ]";
    int cx = (PANT_W - (int)campo.size()) / 2;
    int cy = y + 5;
    r.texto(cx, cy, campo, C_VERDE);
    r.resaltar(cx, cy, (int)campo.size());
    r.textoCentrado(cy + 1, "CARACTERES: " + std::to_string(entrada.size()) + "/" + std::to_string(MAX_PASSWORD), C_CIAN);

    if (!error.empty())
        r.textoCentrado(y + 8, "!! " + error + " !!", C_ROJO);
    else
        r.textoCentrado(y + 8, "MAYUSCULAS Y MINUSCULAS CUENTAN", C_AZUL);
    r.textoCentrado(y + 10, "A-Z a-z 0-9   BACKSPACE: borrar", C_BLANCO);
    r.textoCentrado(y + 11, "ENTER: confirmar   ESC: volver al menu", C_CIAN);
    r.textoCentrado(21, "JUNE.EXE // SECRET ACCESS MODE", C_AZUL);
}

// Texto corto del encuentro de jefes elegido en el menu debug.
static std::string resumenEncuentroDebug(const ConfigDebug& cfg) {
    switch (cfg.encuentro) {
    case ENC_SELECCION: {
        std::string s;
        for (int i = 0; i < NUM_JEFES; i++) {
            if (!cfg.jefes[i]) continue;
            if (!s.empty()) s += " + ";
            s += nombreJefe(i);
        }
        if (s.empty()) return "Seleccion (ningun jefe marcado)";
        if (!cfg.simultaneo && cfg.numJefesSeleccionados() > 1) s += " (solo el primero)";
        return "Seleccion: " + s;
    }
    case ENC_ALEATORIO:
        return "Aleatorio: 1 jefe al azar";
    case ENC_ALEATORIO_MULTI:
        return cfg.simultaneo ? "Aleatorio multi-jefe: 2 o 3 a la vez"
                              : "Aleatorio multi-jefe (simultaneo OFF: 1 jefe)";
    default:
        return "Normal (progresion del modo)";
    }
}

// Menu debug de MothLogic: cuatro secciones (habilidades, jefes, oleada y
// sesion). Lee el catalogo de mejoras y el registro de jefes existentes.
void HUDManager::debugMenu(Renderer& r, const ConfigDebug& cfg, int seccion, int seleccion,
                           bool editandoOleada, const std::string& bufferOleada,
                           const std::string& mensaje, int cuadro) {
    r.textoCentrado(0, "MOTHLOGIC // DEBUG CONSOLE", C_MAGENTA);
    static const char* tabs[4] = { "1 HABILIDADES", "2 JEFES", "3 OLEADA", "4 SESION" };
    int tx = 5;
    for (int i = 0; i < 4; i++) {
        std::string t = "[ " + std::string(tabs[i]) + " ]";
        r.texto(tx, 1, t, i == seccion ? C_AMARILLO : C_AZUL);
        if (i == seccion) r.resaltar(tx, 1, (int)t.size());
        tx += (int)t.size() + 2;
    }
    r.texto(1, 2, std::string(PANT_W - 2, '='), C_AZUL);

    if (seccion == 0) {
        r.texto(2, 3, "HABILIDADES DE TIENDA  ENTER/ESPACIO: activar o desactivar", C_CIAN);
        for (int i = 0; i < M_TOTAL; i++) {
            const MejoraDef& m = definicionMejora(i);
            int y = 5 + i;
            std::string estado = cfg.habilidades[i] ? "[ON ]" : "[OFF]";
            int color = cfg.habilidades[i] ? C_VERDE : C_BLANCO;
            r.texto(3, y, estado + " " + m.nombre, color);
            r.texto(29, y, m.descripcion, color);
            if (i == seleccion) r.resaltar(2, y, PANT_W - 4);
        }
        r.texto(3, 5 + M_TOTAL + 1, "Se aplican al iniciar la partida, sin pasar por la tienda.", C_CIAN);
        r.texto(3, 5 + M_TOTAL + 2, "Activas: " + std::to_string(cfg.numHabilidadesActivas()) + "/" + std::to_string(M_TOTAL), C_AMARILLO);
    }
    else if (seccion == 1) {
        r.texto(2, 3, "ENCUENTRO DE JEFES  ENTER: elegir modo o marcar jefes", C_CIAN);
        auto radio = [](bool on) { return std::string(on ? "(*) " : "( ) "); };
        std::string l0 = radio(cfg.encuentro == ENC_NORMAL) + "Progresion normal (sin jefes forzados)";
        std::string l1 = radio(cfg.encuentro == ENC_ALEATORIO) + "ALEATORIO: 1 jefe al azar";
        std::string l2 = radio(cfg.encuentro == ENC_ALEATORIO_MULTI) + "ALEATORIO MULTI-JEFE: encuentro al azar";
        r.texto(3, 5, l0, C_BLANCO);
        r.texto(3, 6, l1, C_BLANCO);
        r.texto(3, 7, l2, C_BLANCO);
        if (seleccion == 0) r.resaltar(2, 5, PANT_W - 4);
        if (seleccion == 1) r.resaltar(2, 6, PANT_W - 4);
        if (seleccion == 2) r.resaltar(2, 7, PANT_W - 4);
        for (int i = 0; i < NUM_JEFES; i++) {
            int y = 9 + i;
            std::string l = std::string(cfg.jefes[i] ? "[x] " : "[ ] ") + nombreJefe(i) + " - " + descripcionJefe(i);
            r.texto(3, y, l, cfg.jefes[i] ? C_VERDE : C_BLANCO);
            if (seleccion == 3 + i) r.resaltar(2, y, PANT_W - 4);
        }
        int sy = 9 + NUM_JEFES + 1;
        std::string sim = std::string("JEFES SIMULTANEOS: ") + (cfg.simultaneo ? "ON" : "OFF") +
            "   (max " + std::to_string(MAX_JEFES_SIMULTANEOS) + " a la vez)";
        r.texto(3, sy, sim, cfg.simultaneo ? C_VERDE : C_BLANCO);
        if (seleccion == 3 + NUM_JEFES) r.resaltar(2, sy, PANT_W - 4);
        r.texto(3, sy + 2, "EL JUEGO pelea solo: usa su cine y su final propios.", C_AZUL);
        r.texto(3, sy + 3, "Con simultaneos OFF se usa solo el primer jefe marcado.", C_AZUL);
    }
    else if (seccion == 2) {
        r.texto(2, 3, "OLEADA INICIAL  cualquier entero positivo (1 .. 1000000000000)", C_CIAN);
        std::string campo;
        if (editandoOleada) campo = bufferOleada + (((cuadro / 12) % 2 == 0) ? "_" : " ");
        else campo = std::to_string(cfg.oleadaInicial);
        std::string l0 = "OLEADA INICIAL: [ " + campo + " ]";
        if (!editandoOleada) l0 += "   ENTER: escribir numero";
        r.texto(3, 5, l0, editandoOleada ? C_VERDE : C_AMARILLO);
        if (seleccion == 0) r.resaltar(2, 5, PANT_W - 4);
        static const long long pasos[6] = { -1000, -100, -1, 1, 100, 1000 };
        for (int i = 0; i < 6; i++) {
            long long v = pasos[i] < 0 ? -pasos[i] : pasos[i];
            std::string l = std::string(pasos[i] < 0 ? "[-] Restar " : "[+] Sumar ") + std::to_string(v);
            r.texto(5, 7 + i, l, C_BLANCO);
            if (seleccion == 1 + i) r.resaltar(2, 7 + i, PANT_W - 4);
        }
        if (editandoOleada) {
            r.texto(3, 15, "Escribe digitos, BACKSPACE borra, ENTER confirma, ESC cancela.", C_VERDE);
        }
        else {
            r.texto(3, 15, "Usa ENTER en los controles o IZQ/DER para ajustar de 1 en 1.", C_CIAN);
            r.texto(3, 16, "La oleada fija la dificultad, los enemigos y los jefes de Purgatorio.", C_AZUL);
        }
    }
    else {
        r.texto(2, 3, "CONFIGURACION DE SESION", C_CIAN);
        static const char* onoff[2] = { "OFF", "ON" };
        std::string l0 = std::string("MODO DE JUEGO: ") + (cfg.modo == MODO_PURGATORIO ? "PURGATORIO" : "HISTORIA");
        std::string l1 = std::string("VIDA INFINITA: ") + onoff[cfg.vidaInfinita ? 1 : 0];
        std::string l2 = std::string("JEFES SIMULTANEOS: ") + onoff[cfg.simultaneo ? 1 : 0];
        std::string l3 = "OLEADA INICIAL: " + std::to_string(cfg.oleadaInicial) + "   (ENTER: ir a Oleada)";
        std::string l4 = "ENCUENTRO: " + resumenEncuentroDebug(cfg);
        std::string l5 = ">>> INICIAR PARTIDA <<<";
        std::string l6 = "RESTABLECER CONFIGURACION";
        std::string l7 = "VOLVER AL MENU PRINCIPAL";
        r.texto(4, 5, l0, C_BLANCO);
        r.texto(4, 6, l1, cfg.vidaInfinita ? C_VERDE : C_BLANCO);
        r.texto(4, 7, l2, cfg.simultaneo ? C_VERDE : C_BLANCO);
        r.texto(4, 8, l3, C_BLANCO);
        r.texto(4, 9, l4, C_BLANCO);
        r.texto(24, 11, l5, C_VERDE);
        r.resaltar(24, 11, (int)l5.size());
        if (seleccion == 5) r.resaltar(22, 11, 36);
        r.texto(32, 14, l6, C_AMARILLO);
        r.texto(32, 16, l7, C_ROJO);
        if (seleccion == 0) r.resaltar(3, 5, 74);
        if (seleccion == 1) r.resaltar(3, 6, 74);
        if (seleccion == 2) r.resaltar(3, 7, 74);
        if (seleccion == 3) r.resaltar(3, 8, 74);
        if (seleccion == 4) r.resaltar(3, 9, 74);
        if (seleccion == 6) r.resaltar(31, 14, (int)l6.size() + 2);
        if (seleccion == 7) r.resaltar(31, 16, (int)l7.size() + 2);
        r.texto(4, 18, "HABILIDADES ACTIVAS: " + std::to_string(cfg.numHabilidadesActivas()) + "/" + std::to_string(M_TOTAL), C_CIAN);
        r.texto(4, 19, "ENTER o A/D: cambiar valor.   La partida arranca con esta configuracion.", C_AZUL);
    }
    r.texto(2, 21, "FLECHAS/WASD: mover   IZQ/DER o A/D: ajustar   ENTER/ESPACIO: activar", C_CIAN);
    if (!mensaje.empty()) r.textoCentrado(22, mensaje, C_VERDE);
    else r.textoCentrado(22, "TAB o 1-4: cambiar seccion   ESC: volver al menu", C_CIAN);
}

// Submenu de opciones: solo control de volumen, con barra de nivel y seleccion
// resaltada. El nivel se conserva en el StateManager durante toda la sesion.
void HUDManager::opciones(Renderer& r, int seleccion, int volumen) {
    r.textoCentrado(4, "OPCIONES", C_AMARILLO);
    r.textoCentrado(6, "CONTROL DE VOLUMEN", C_CIAN);

    int llenos = volumen / 10;
    if (llenos < 0) llenos = 0;
    if (llenos > 10) llenos = 10;
    std::string barra = "Volumen: [";
    for (int i = 0; i < 10; i++) barra += (i < llenos) ? "\xE2\x96\x88" : "\xE2\x96\x91";
    barra += "] " + std::to_string(volumen) + "%";
    r.textoUTF8Centrado(9, barra, C_VERDE);

    static const char* entradas[2] = { "Subir volumen  [+]    ", "Bajar volumen  [-]    " };
    for (int i = 0; i < 2; i++) {
        int x = (PANT_W - (int)std::string(entradas[i]).size()) / 2;
        r.texto(x, 12 + i, entradas[i], C_BLANCO);
        if (i == seleccion) r.resaltar(x, 12 + i, (int)std::string(entradas[i]).size());
    }
    r.textoCentrado(17, "ENTER: ajustar   ESC o Q: volver al menu", C_CIAN);
}

// Creditos del equipo con retorno al menu.
void HUDManager::creditos(Renderer& r) {
    r.textoCentrado(4, "CREDITOS", C_AMARILLO);
    r.textoCentrado(6, "THE LEGEND OF JUNE", C_CIAN);
    r.textoCentrado(8, "Andres Rodriguez Orozco", C_BLANCO);
    r.textoCentrado(9, "Sebastian Marin Mora", C_BLANCO);
    r.textoCentrado(10, "Julian Solorzano Hernandez", C_BLANCO);
    r.textoCentrado(11, "Abril Gonzalez Morales", C_BLANCO);
    r.textoCentrado(14, "Arquitectura de Computadores - TEC", C_BLANCO);
    r.textoCentrado(15, "II Semestre 2026", C_BLANCO);
    r.textoCentrado(19, "ENTER, ESC o Q para volver al menu", C_VERDE);
}

// Pantalla de victoria tras derrotar al jefe final.
void HUDManager::victoria(Renderer& r, int puntaje) {
    r.textoCentrado(7, "  MODO HISTORIA COMPLETADO  ", C_AMARILLO);
    r.textoCentrado(9, "VICTORIA", C_VERDE);
    r.textoCentrado(11, "La leyenda de June se ha completado", C_BLANCO);
    r.textoCentrado(13, "Puntaje final: " + std::to_string(puntaje), C_CIAN);
    r.textoCentrado(17, "ENTER para volver al menu", C_VERDE);
    r.textoCentrado(18, "Q para salir", C_BLANCO);
}

// Aviso de pausa.
void HUDManager::pausa(Renderer& r) {
    r.textoCentrado(11, "  PAUSA  ", C_AMARILLO);
    r.textoCentrado(12, " P para continuar ", C_BLANCO);
}

// Pantalla de fin de partida con la oleada alcanzada y los puntos.
void HUDManager::derrota(Renderer& r, const DatosHUD& d) {
    r.textoCentrado(9, "  FIN DE PARTIDA  ", C_ROJO);
    r.textoCentrado(11, " Llegaste a la oleada " + std::to_string(d.oleada) + " ", C_BLANCO);
    r.textoCentrado(12, " Puntos: " + std::to_string(d.puntaje) + " ", C_BLANCO);
    r.textoCentrado(14, " ENTER para volver al menu ", C_VERDE);
}

// Tienda de mejoras: panel ASCII sobre la arena con las 3 ofertas de la visita.
// Mismo estilo que el HUD (marco de '+', '-' y '|', titulo amarillo, datos cian).
void HUDManager::tienda(Renderer& r, const TiendaMejoras& t, int rondas, long long siguienteOleada) {
    const int TW = 56, TH = 15;
    int x = (PANT_W - TW) / 2, y = 4;
    r.limpiarZona(x, y, TW, TH);
    std::string borde = "+" + std::string(TW - 2, '-') + "+";
    r.texto(x, y, borde, C_AMARILLO);
    r.texto(x, y + TH - 1, borde, C_AMARILLO);
    for (int f = 1; f < TH - 1; f++) {
        r.texto(x, y + f, "|", C_AMARILLO);
        r.texto(x + TW - 1, y + f, "|", C_AMARILLO);
    }
    r.textoCentrado(y + 1, "TIENDA DE MEJORAS", C_AMARILLO);
    r.textoCentrado(y + 2, "Elige UNA mejora: 1, 2 o 3", C_BLANCO);
    int fy = y + 4;
    for (int i = 0; i < t.numOfertas(); i++) {
        const MejoraDef& m = definicionMejora(t.oferta(i));
        r.texto(x + 3, fy, "[" + std::to_string(i + 1) + "] " + m.nombre, C_VERDE);
        r.texto(x + 7, fy + 1, m.descripcion, C_BLANCO);
        fy += 3;
    }
    std::string pie = "Rondas completadas: " + std::to_string(rondas) +
        "   Proxima oleada: " + std::to_string(siguienteOleada);
    r.textoCentrado(y + TH - 3, pie, C_CIAN);
    r.textoCentrado(y + TH - 2, "El juego sigue en pausa hasta que elijas", C_CIAN);
}

// Collision Detector 
// Llama a colisiones() y devuelve la matriz de resultados (res[i*nb + j]).
const uint8_t* CollisionDetector::comparar(const Rect* a, uint32_t na, const Rect* b, uint32_t nb) {
    if (na > (uint32_t)MAX_ENT) na = MAX_ENT;
    if (nb > (uint32_t)MAX_ENT) nb = MAX_ENT;
    colisiones(a, na, b, nb, res);
    return res;
}


// Si la entidad quedo dentro de una pared, la regresa a su posicion anterior; primero
// intenta conservar un eje para que pueda deslizarse a lo largo de la pared.
void CollisionDetector::frenarContraPared(const Arena& arena, int32_t* p, const int32_t* q) {
    int cx = aCelda(p[0]), cy = aCelda(p[1]);
    if (!arena.esPared(cx, cy)) return;
    int qx = aCelda(q[0]), qy = aCelda(q[1]);
    if (!arena.esPared(cx, qy)) {
        p[1] = q[1];
    } else if (!arena.esPared(qx, cy)) {
        p[0] = q[0];
    } else {
        p[0] = q[0];
        p[1] = q[1];
    }
}

// Version 2x2: el jefe solo esta fuera de la pared si sus cuatro celdas lo estan.
void CollisionDetector::frenarContraPared2x2(const Arena& arena, int32_t* p, const int32_t* q) {
    int cx = aCelda(p[0]), cy = aCelda(p[1]);
    int qx = aCelda(q[0]), qy = aCelda(q[1]);
    auto bloqueado = [&arena](int x, int y) {
        return arena.esPared(x, y) || arena.esPared(x + 1, y) ||
               arena.esPared(x, y + 1) || arena.esPared(x + 1, y + 1);
    };
    if (!bloqueado(cx, cy)) return;
    if (!bloqueado(cx, qy)) {
        p[1] = q[1];
    } else if (!bloqueado(qx, cy)) {
        p[0] = q[0];
    } else {
        p[0] = q[0];
        p[1] = q[1];
    }
}

// Desplaza una entidad (empuje) en 8 pasos, deteniendose antes de entrar en una pared.
void CollisionDetector::desplazarSinPared(const Arena& arena, int32_t* pos, int32_t* prev, int32_t dx, int32_t dy) {
    const int PASOS = 8;
    for (int k = 0; k < PASOS; k++) {
        int32_t nx = pos[0] + dx / PASOS, ny = pos[1] + dy / PASOS;
        if (arena.esPared(aCelda(nx), aCelda(ny))) break;
        pos[0] = nx;
        pos[1] = ny;
    }
    prev[0] = pos[0];
    prev[1] = pos[1];
}

// Modo de rendimiento (--bench) 
// Tiempo actual en nanosegundos (CLOCK_MONOTONIC).
static long long ahoraNs() {
    timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (long long)t.tv_sec * 1000000000LL + t.tv_nsec;
}

// Mide (en microsegundos) el trabajo de mover_entidades() de un cuadro: jugador + n enemigos + n proyectiles.
static double medirMover(int n, int reps) {
    std::vector<int32_t> pj(2, 0), vj(2, 3), pe(2 * n, 100), ve(2 * n, 7), pp(2 * n, 50), vp(2 * n, 5);
    long long t0 = ahoraNs();
    for (int r = 0; r < reps; r++) {
        mover_entidades(pj.data(), vj.data(), 2);
        mover_entidades(pe.data(), ve.data(), 2 * n);
        mover_entidades(pp.data(), vp.data(), 2 * n);
    }
    return (ahoraNs() - t0) / 1000.0 / reps;
}

// Mide las tres comparaciones de un cuadro: jugador-enemigos, golpe-enemigos y proyectiles-jugador.
static double medirColisiones(int n, int reps) {
    std::vector<Rect> re(n), rp(n);
    for (int i = 0; i < n; i++) {
        re[i] = Rect{(i * 7) % 58, (i * 3) % 18, 1, 1};
        rp[i] = Rect{(i * 5) % 58, (i * 11) % 18, 1, 1};
    }
    Rect rj{30, 10, 1, 1}, z{31, 9, 3, 2};
    std::vector<uint8_t> res(MAX_ENT * MAX_ENT);
    long long t0 = ahoraNs();
    for (int r = 0; r < reps; r++) {
        colisiones(&rj, 1, re.data(), n, res.data());
        colisiones(&z, 1, re.data(), n, res.data());
        colisiones(rp.data(), n, &rj, 1, res.data());
    }
    return (ahoraNs() - t0) / 1000.0 / reps;
}

// Mide copiar_sprite() para los 2n+1 sprites de un cuadro.
static double medirSprites(int n, int reps) {
    std::vector<char> buf(PANT_W * PANT_H, ' ');
    char simbolo = 'S';
    DatosSprite d;
    d.buffer = buf.data();
    d.bufAncho = PANT_W;
    d.bufAlto = PANT_H;
    d.sprite = &simbolo;
    d.spAncho = 1;
    d.spAlto = 1;
    long long t0 = ahoraNs();
    for (int r = 0; r < reps; r++) {
        for (int i = 0; i < 2 * n + 1; i++) {
            d.x = ARENA_X + (i * 7) % VISTA_W;
            d.y = ARENA_Y + (i * 3) % VISTA_H;
            copiar_sprite(&d);
        }
    }
    return (ahoraNs() - t0) / 1000.0 / reps;
}

// Imprime el tiempo por cuadro, el de cada rutina y la fraccion f del cuadro que
// ocupan las rutinas (dato para la Ley de Amdahl). Para medir tambien el refresh de
// ncurses hay que correrlo en una terminal real, sin --sin-pantalla.
void reporteBench(const BenchCuadro& b) {
    if (b.cuadros == 0) return;
#ifdef USAR_ASM
    const char* version = "ensamblador AA32";
#else
    const char* version = "C++";
#endif
    printf("=== BENCH  N=%d  (%d cuadros, rutinas en %s) ===\n", b.n, b.cuadros, version);
    if (!b.conPantalla)
        printf("(sin pantalla: el refresco de ncurses NO se midio)\n");
    printf("Tiempo promedio por cuadro:\n");
    printf("  cuadro completo : %10.2f us\n", b.total_us);
    printf("    logica        : %10.2f us\n", b.logica_us);
    printf("    pintar buffer : %10.2f us\n", b.pintar_us);
    printf("    refresh()     : %10.2f us\n", b.refresco_us);

    const int reps = 20000;
    double tm = medirMover(b.n, reps);
    double tc = medirColisiones(b.n, reps);
    double ts = medirSprites(b.n, reps);
    printf("Rutinas (trabajo de un cuadro, medido aislado, %d repeticiones):\n", reps);
    printf("  mover_entidades x3 : %10.3f us\n", tm);
    printf("  colisiones x3      : %10.3f us\n", tc);
    printf("  copiar_sprite x%-3d : %10.3f us\n", 2 * b.n + 1, ts);
    double suma = tm + tc + ts;
    printf("  suma rutinas       : %10.3f us\n", suma);
    if (b.total_us > 0)
        printf("Fraccion f del cuadro en las rutinas (para Amdahl): %.4f\n", suma / b.total_us);
}

// Game Engine 
// Ctrl+C o SIGTERM piden salir de forma ordenada (se restaura la terminal).
volatile std::sig_atomic_t senalSalir = 0;

static void alSenal(int) { senalSalir = 1; }

void instalarSenales() {
    std::signal(SIGINT, alSenal);
    std::signal(SIGTERM, alSenal);
}

// Aplica un comando a la maquina de estados (ver la descripcion de StateManager).
void StateManager::procesar(const Comando& c, bool& iniciarPartida, bool& salir, bool& navegar) {
    navegar = false;
    if (c.accion == SALIR) {
        // En los submenus Q/Esc vuelven al menu; en el resto de estados sale.
        if (estado == E_OPCIONES || estado == E_CREDITOS) {
            estado = E_MENU;
            return;
        }
        salir = true;
        return;
    }
    switch (estado) {
        case E_BOOT:
            break;
        case E_MENU:
            if (c.accion == MOVER && c.dir == ARRIBA) { selMenu = (selMenu + 5) % 6; navegar = true; }
            else if (c.accion == MOVER && c.dir == ABAJO) { selMenu = (selMenu + 1) % 6; navegar = true; }
            else if (c.accion == ENTER) {
                if (selMenu == 0) {
                    modo = MODO_HISTORIA;
                    estado = E_JUGANDO;
                    iniciarPartida = true;
                }
                else if (selMenu == 1) {
                    modo = MODO_PURGATORIO;
                    estado = E_JUGANDO;
                    iniciarPartida = true;
                }
                else if (selMenu == 2) { selOpc = 0; estado = E_OPCIONES; }
                else if (selMenu == 3) estado = E_CREDITOS;
                else if (selMenu == 4) estado = E_PASSWORD;
                else salir = true;
            }
            break;
        case E_PASSWORD:
        case E_DEBUG:
            // Los maneja GameEngine con teclas crudas (texto y navegacion propia).
            break;
        case E_OPCIONES:
            if (c.accion == MOVER && c.dir == ARRIBA) { selOpc = 0; navegar = true; }
            else if (c.accion == MOVER && c.dir == ABAJO) { selOpc = 1; navegar = true; }
            else if (c.accion == ENTER) {
                if (selOpc == 0) vol = std::min(100, vol + 10);
                else vol = std::max(0, vol - 10);
            }
            break;
        case E_CREDITOS:
            if (c.accion == ENTER) estado = E_MENU;
            break;
        case E_JUGANDO:
            if (c.accion == PAUSA) estado = E_PAUSA;
            break;
        case E_PAUSA:
            if (c.accion == PAUSA) estado = E_JUGANDO;
            break;
        case E_TIENDA:
            // La tienda la maneja GameEngine::procesarTienda(), no la maquina de estados.
            break;
        case E_CINE:
            // El cine lo maneja GameEngine::actualizarCine().
            break;
        case E_FIN:
            if (c.accion == ENTER) estado = E_MENU;
            break;
        case E_VICTORIA:
            if (c.accion == ENTER) estado = E_MENU;
            break;
    }
}

// Lee el titulo del menu desde el disco, tal cual. Se aceptan los nombres y
// ubicaciones usados por el proyecto (ASSETS/TITLE.txt y title.txt).
void GameEngine::cargarTitulo() {
    titulo.clear();
    const char* rutas[] = {
        "ASSETS/TITLE.txt", "ASSETS/title.txt", "title.txt", "TITLE.txt"
    };
    std::ifstream archivo;
    for (const char* ruta : rutas) {
        archivo.clear();
        archivo.open(ruta, std::ios::binary);
        if (archivo.is_open()) break;
    }
    if (!archivo.is_open()) return;
    std::string linea;
    while (std::getline(archivo, linea)) {
        if (!linea.empty() && linea.back() == '\r') linea.pop_back();
        titulo.push_back(linea);
    }
    while (!titulo.empty() && titulo.back().empty()) titulo.pop_back();
}

// Inicia ncurses, el renderer, la semilla aleatoria y carga el titulo y el primer mapa.
void GameEngine::inicializar() {
    std::srand((unsigned)std::time(nullptr));
    audio.iniciar();
    input.iniciar();
    render.iniciar();
    cargarTitulo();
    cargarMapa(0);
}

// Carga mapaN.txt (N = i+1); si falta el archivo usa la arena por defecto.
void GameEngine::cargarMapa(int i) {
    if (i < 0 || i >= NUM_MAPAS) i = 0;
    mapa = i;
    char ruta[32];
    std::snprintf(ruta, sizeof(ruta), "mapa%d.txt", i + 1);
    if (!arena.cargar(ruta)) arena.generarPorDefecto();
}

// Cambia a otro mapa al azar entre oleadas y reubica al jugador y los corazones si quedaron en una pared.
void GameEngine::siguienteMapa() {
    int r = std::rand() % (NUM_MAPAS - 1);
    if (r >= mapa) r++;
    cargarMapa(r);
    int cx = aCelda(jugador.pos[0]), cy = aCelda(jugador.pos[1]);
    arena.libreCerca(cx, cy);
    jugador.pos[0] = jugador.prev[0] = aFijo(cx);
    jugador.pos[1] = jugador.prev[1] = aFijo(cy);
    jugador.vel[0] = jugador.vel[1] = 0;
    for (uint32_t i = 0; i < corazones.n; i++) {
        int hx = aCelda(corazones.pos[2 * i]), hy = aCelda(corazones.pos[2 * i + 1]);
        if (arena.esPared(hx, hy) || arena.esPared(hx + 1, hy)) {
            arena.libreCerca(hx, hy);
            if (arena.esPared(hx + 1, hy)) hx--;
            corazones.pos[2 * i] = corazones.prev[2 * i] = aFijo(hx);
            corazones.pos[2 * i + 1] = corazones.prev[2 * i + 1] = aFijo(hy);
        }
    }
}

// Reinicia todo para una partida nueva: mapa, jugador, enemigos, proyectiles, corazones, oleada y puntos.
void GameEngine::nuevaPartida(int mapaFijo) {
    // Cada partida arranca limpia: el modo elegido en el menu no deja restos de
    // la partida anterior (jefes, cine, victoria, tienda, oleadas, puntaje).
    modo = usarDebug ? configDebug.modo : estados.modoJuego();
    oleadas.configurar(modo == MODO_PURGATORIO);
    cargarMapa(mapaFijo >= 0 ? mapaFijo : std::rand() % NUM_MAPAS);
    int cx = ARENA_W / 2, cy = ARENA_H / 2;
    arena.libreCerca(cx, cy);
    enemigos.n = 0;
    proyectiles.n = 0;
    corazones.n = 0;
    bombas.n = 0;
    muros.n = 0;
    avisos.n = 0;
    serpiente.activa = false;
    jefeActivo = false;
    numJefesEncuentro = 0;
    corazonRoto = false;
    partidaGanada = false;
    ultimoJefePurg = -1;
    cineFase = -1;
    cineTimer = cineLinea = 0;
    rojoBorde = 0;
    for (int i = 0; i < NUM_JEFES; i++) {
        jefesEncuentro[i] = false;
        jefesAbatidos[i] = false;
        vidaMaxJefe[i] = 0;
        jefesVencidos[i] = false;
    }
    oleadas.reiniciar();
    efectos = EfectosMejoras{};          // cada partida empieza sin mejoras
    tienda.reiniciar();
    rondasCompletadas = 0;
    puntaje = 0;
    esperando = true;
    pausaOleada = 20;

    // Capa de configuracion (debug o password). Solo cambia parametros de
    // inicializacion: reutiliza jugador, tienda, oleadas, jefes y mapas.
    long long oleadaInicial = 1;
    bool vidaInfinita = hpInfinitaSesion && !usarDebug;
    if (usarDebug) {
        oleadaInicial = configDebug.oleadaInicial;
        if (oleadaInicial < 1) oleadaInicial = 1;
        if (oleadaInicial > WAVE_MAX) oleadaInicial = WAVE_MAX;
        vidaInfinita = configDebug.vidaInfinita;
        for (int t = 0; t < M_TOTAL; t++) {
            if (!configDebug.habilidades[t]) continue;
            TiendaMejoras::aplicarMejora(t, efectos);
            tienda.marcarAdquirida(t);
        }
    }
    jugador.reiniciar(cx, cy);
    jugador.aplicarMejoras(efectos);
    jugador.activarVidaInfinita(vidaInfinita);
    // Empezar en la oleada N: se marca N-1 como completada para que el primer
    // lanzamiento sea N y no se repitan oleadas anteriores.
    oleadas.fijarOleada(oleadaInicial > 1 ? oleadaInicial - 1 : 0);

    // Encuentro de jefes forzado desde el menu debug: arranca de inmediato.
    if (usarDebug && configDebug.encuentro != ENC_NORMAL) {
        int ids[MAX_JEFES_SIMULTANEOS];
        int n = 0;
        elegirJefesDebug(ids, n);
        if (n > 0) iniciarEncuentroJefes(ids, n);
    }
}

// Limpia todo modificador temporal (vida infinita, debug, password, seleccion)
// al volver al menu principal.
void GameEngine::reiniciarTransitorios() {
    usarDebug = false;
    hpInfinitaSesion = false;
    configDebug.reiniciar();
    jugador.activarVidaInfinita(false);
    passwordEntrada.clear();
    passwordError.clear();
    passwordCuadro = 0;
    debugSeccion = 0;
    debugSel = 0;
    debugEditandoOleada = false;
    debugBufferOleada.clear();
    debugMensaje.clear();
    debugCuadro = 0;
}

// Detecta cambios de estado para limpiar la entrada de password y la
// configuracion debug al entrar en cada pantalla.
void GameEngine::sincronizarEstado(EstadoPartida antes) {
    EstadoPartida ahora = estados.actual();
    if (ahora == antes) return;
    if (ahora == E_MENU) {
        reiniciarTransitorios();
    }
    else if (ahora == E_PASSWORD) {
        passwordEntrada.clear();
        passwordError.clear();
        passwordCuadro = 0;
    }
    else if (ahora == E_DEBUG) {
        configDebug.reiniciar();
        debugSeccion = 0;
        debugSel = 0;
        debugEditandoOleada = false;
        debugBufferOleada.clear();
        debugMensaje.clear();
        debugCuadro = 0;
    }
}

// Password IamJune: inicia una partida nueva de Historia con vida infinita.
void GameEngine::iniciarPartidaPassword() {
    usarDebug = false;
    hpInfinitaSesion = true;
    estados.fijarModo(MODO_HISTORIA);
    nuevaPartida();
    estados.forzarJugando();
}

// Boton START GAME del menu debug: aplica la configuracion elegida.
void GameEngine::iniciarPartidaDebug() {
    usarDebug = true;
    hpInfinitaSesion = false;
    estados.fijarModo(configDebug.modo);
    nuevaPartida();
    if (estados.actual() != E_CINE) estados.forzarJugando();
}

// Ciclo principal: ejecuta un cuadro y espera lo que falte hasta completar 33 ms.
int GameEngine::ejecutar() {
    inicializar();
    while (!salir && !senalSalir) {
        timespec inicio;
        clock_gettime(CLOCK_MONOTONIC, &inicio);
        cuadro();
        controlarTiempo(inicio);
    }
    audio.cerrar();
    input.cerrar();
    return 0;
}

// Un cuadro: procesa comandos y estados corre la logica solo si se esta jugando, y dibuja.
// En la tienda no corre logica(): enemigos, proyectiles, tiempos y escudo quedan congelados.
void GameEngine::cuadro() {
    EstadoPartida antes = estados.actual();
    if (antes == E_PASSWORD) {
        procesarPassword(input.leerTeclas());
        sincronizarEstado(antes);
        if (!salir) dibujar();
        return;
    }
    if (antes == E_DEBUG) {
        procesarDebug(input.leerTeclas());
        sincronizarEstado(antes);
        if (!salir) dibujar();
        return;
    }
    std::vector<Comando> cmds = input.leerComandos();
    if (antes == E_BOOT) {
        // Secuencia de arranque: 5 lineas (16 cuadros cada una) + pausa limpia.
        bootFrame++;
        if (bootFrame >= 5 * 16 + 30) estados.terminarBoot();
        if (!salir) dibujar();
        return;
    }
    if (antes == E_TIENDA) {
        procesarTienda(cmds);
        if (!salir) dibujar();
        return;
    }
    if (antes == E_CINE) {
        actualizarCine();
        if (!salir) dibujar();
        return;
    }
    bool iniciar = false;
    for (size_t i = 0; i < cmds.size(); i++) {
        bool navegar = false;
        estados.procesar(cmds[i], iniciar, salir, navegar);
        if (navegar) audio.seleccion();
    }
    if (salir) return;
    if (iniciar) {
        // Partida normal desde el menu: nunca hereda debug ni vida infinita.
        usarDebug = false;
        hpInfinitaSesion = false;
        nuevaPartida();
    }
    if (estados.actual() == E_JUGANDO) logica(cmds);
    sincronizarEstado(antes);
    dibujar();
}

// Pantalla de password: captura texto, retroceso, ENTER y ESC.
void GameEngine::procesarPassword(const std::vector<int>& teclas) {
    passwordCuadro++;
    for (size_t i = 0; i < teclas.size(); i++) {
        int k = teclas[i];
        if (k == TECLA_ESC) {
            passwordEntrada.clear();
            passwordError.clear();
            estados.volverAlMenu();
            return;
        }
        if (k == '\n' || k == '\r' || k == KEY_ENTER) {
            if (passwordEntrada == "IamJune") {
                passwordEntrada.clear();
                passwordError.clear();
                audio.seleccion();
                iniciarPartidaPassword();
                return;
            }
            if (passwordEntrada == "MothLogic") {
                passwordEntrada.clear();
                passwordError.clear();
                audio.seleccion();
                configDebug.reiniciar();
                estados.abrirDebug();
                return;
            }
            passwordEntrada.clear();
            passwordError = "PASSWORD INVALIDO";
            continue;
        }
        if (k == KEY_BACKSPACE || k == 127 || k == 8) {
            if (!passwordEntrada.empty()) passwordEntrada.pop_back();
            passwordError.clear();
            continue;
        }
        if (k >= 32 && k <= 126) {
            if ((int)passwordEntrada.size() < MAX_PASSWORD) {
                passwordEntrada.push_back((char)k);
                passwordError.clear();
            }
        }
    }
}

// Filas de cada seccion del menu debug (se derivan de los catalogos existentes).
int GameEngine::filasSeccionDebug(int seccion) {
    if (seccion == 0) return M_TOTAL;
    if (seccion == 1) return 3 + NUM_JEFES + 1;
    if (seccion == 2) return 7;
    return 8;
}

// Menu debug: navegacion por teclado, edicion numerica de oleada y acciones.
void GameEngine::procesarDebug(const std::vector<int>& teclas) {
    debugCuadro++;
    for (size_t i = 0; i < teclas.size(); i++) {
        int k = teclas[i];
        if (debugEditandoOleada) {
            if (k == TECLA_ESC) {
                debugEditandoOleada = false;
                debugBufferOleada.clear();
                debugMensaje = "Edicion cancelada";
            }
            else if (k == '\n' || k == '\r' || k == KEY_ENTER) {
                if (debugBufferOleada.empty()) {
                    debugMensaje = "Oleada invalida: escribe un entero positivo";
                }
                else {
                    long long valor = 0;
                    bool ok = true;
                    for (size_t d = 0; d < debugBufferOleada.size(); d++) {
                        int dig = debugBufferOleada[d] - '0';
                        if (dig < 0 || dig > 9) { ok = false; break; }
                        if (valor > (WAVE_MAX - dig) / 10) { valor = WAVE_MAX; ok = true; break; }
                        valor = valor * 10 + dig;
                    }
                    if (!ok || valor < 1) {
                        debugMensaje = "Oleada invalida: minimo 1";
                    }
                    else {
                        if (valor > WAVE_MAX) valor = WAVE_MAX;
                        configDebug.oleadaInicial = valor;
                        debugMensaje = "Oleada inicial fijada en " + std::to_string(valor);
                    }
                }
                debugEditandoOleada = false;
                debugBufferOleada.clear();
            }
            else if (k == KEY_BACKSPACE || k == 127 || k == 8) {
                if (!debugBufferOleada.empty()) debugBufferOleada.pop_back();
            }
            else if (k >= '0' && k <= '9') {
                if (debugBufferOleada.size() < 18) debugBufferOleada.push_back((char)k);
            }
            continue;
        }

        if (k == TECLA_ESC) {
            estados.volverAlMenu();
            return;
        }
        if (k == '\t') {
            debugSeccion = (debugSeccion + 1) % 4;
            debugSel = 0;
            debugMensaje.clear();
            continue;
        }
        if (k >= '1' && k <= '4') {
            debugSeccion = k - '1';
            debugSel = 0;
            debugMensaje.clear();
            continue;
        }
        int filas = filasSeccionDebug(debugSeccion);
        if (k == KEY_UP || k == 'w' || k == 'W') {
            debugSel = (debugSel + filas - 1) % filas;
            debugMensaje.clear();
            continue;
        }
        if (k == KEY_DOWN || k == 's' || k == 'S') {
            debugSel = (debugSel + 1) % filas;
            debugMensaje.clear();
            continue;
        }
        bool izquierda = (k == KEY_LEFT || k == 'a' || k == 'A');
        bool derecha = (k == KEY_RIGHT || k == 'd' || k == 'D');
        bool activar = (k == '\n' || k == '\r' || k == KEY_ENTER || k == ' ');
        if (!izquierda && !derecha && !activar) continue;

        if (debugSeccion == 0) {
            if (activar || izquierda || derecha) {
                configDebug.habilidades[debugSel] = !configDebug.habilidades[debugSel];
                debugMensaje = std::string(definicionMejora(debugSel).nombre) +
                    (configDebug.habilidades[debugSel] ? ": ON" : ": OFF");
            }
        }
        else if (debugSeccion == 1) {
            int nBoss = 3 + NUM_JEFES;
            if (debugSel <= 2) {
                if (izquierda || derecha) {
                    debugSel = (debugSel + (derecha ? 1 : 2)) % 3;
                }
                if (activar || izquierda || derecha) {
                    if (debugSel == 0) configDebug.encuentro = ENC_NORMAL;
                    else if (debugSel == 1) configDebug.encuentro = ENC_ALEATORIO;
                    else configDebug.encuentro = ENC_ALEATORIO_MULTI;
                    for (int b = 0; b < NUM_JEFES; b++) configDebug.jefes[b] = false;
                    debugMensaje = (debugSel == 0) ? "Encuentro: normal"
                        : (debugSel == 1 ? "Encuentro: aleatorio (1 jefe)" : "Encuentro: aleatorio multi-jefe");
                }
            }
            else if (debugSel < nBoss) {
                int b = debugSel - 3;
                if (configDebug.jefes[b]) {
                    configDebug.jefes[b] = false;
                    if (configDebug.encuentro == ENC_SELECCION && configDebug.numJefesSeleccionados() == 0)
                        configDebug.encuentro = ENC_NORMAL;
                    debugMensaje = std::string(nombreJefe(b)) + ": fuera";
                }
                else {
                    if (b == JEFE_JUEGO) {
                        for (int j = 0; j < NUM_JEFES; j++) configDebug.jefes[j] = false;
                        configDebug.jefes[JEFE_JUEGO] = true;
                    }
                    else {
                        if (configDebug.jefes[JEFE_JUEGO]) configDebug.jefes[JEFE_JUEGO] = false;
                        if (configDebug.numJefesSeleccionados() >= MAX_JEFES_SIMULTANEOS) {
                            debugMensaje = "Maximo " + std::to_string(MAX_JEFES_SIMULTANEOS) + " jefes a la vez";
                            continue;
                        }
                        configDebug.jefes[b] = true;
                    }
                    configDebug.encuentro = ENC_SELECCION;
                    debugMensaje = std::string(nombreJefe(b)) + ": seleccionado";
                }
            }
            else {
                configDebug.simultaneo = !configDebug.simultaneo;
                debugMensaje = configDebug.simultaneo ? "Jefes simultaneos: ON" : "Jefes simultaneos: OFF";
            }
        }
        else if (debugSeccion == 2) {
            auto ajustar = [this](long long delta) {
                long long v = configDebug.oleadaInicial + delta;
                if (v < 1) v = 1;
                if (v > WAVE_MAX) v = WAVE_MAX;
                configDebug.oleadaInicial = v;
                debugMensaje = "Oleada inicial: " + std::to_string(v);
            };
            if (activar && debugSel == 0) {
                debugEditandoOleada = true;
                debugBufferOleada = std::to_string(configDebug.oleadaInicial);
                debugMensaje.clear();
                continue;
            }
            if (activar) {
                static const long long pasos[6] = { -1000, -100, -1, 1, 100, 1000 };
                ajustar(pasos[debugSel - 1]);
            }
            else if (izquierda) ajustar(-1);
            else if (derecha) ajustar(1);
        }
        else {
            if (debugSel == 0) {
                configDebug.modo = (configDebug.modo == MODO_HISTORIA) ? MODO_PURGATORIO : MODO_HISTORIA;
                debugMensaje = configDebug.modo == MODO_PURGATORIO ? "Modo: PURGATORIO" : "Modo: HISTORIA";
            }
            else if (debugSel == 1) {
                configDebug.vidaInfinita = !configDebug.vidaInfinita;
                debugMensaje = configDebug.vidaInfinita ? "Vida infinita: ON" : "Vida infinita: OFF";
            }
            else if (debugSel == 2) {
                configDebug.simultaneo = !configDebug.simultaneo;
                debugMensaje = configDebug.simultaneo ? "Jefes simultaneos: ON" : "Jefes simultaneos: OFF";
            }
            else if (debugSel == 3) {
                debugSeccion = 2;
                debugSel = 0;
                debugMensaje.clear();
            }
            else if (debugSel == 5 && (activar || izquierda || derecha)) {
                audio.seleccion();
                iniciarPartidaDebug();
                return;
            }
            else if (debugSel == 6 && (activar || izquierda || derecha)) {
                configDebug.reiniciar();
                debugEditandoOleada = false;
                debugBufferOleada.clear();
                debugMensaje = "Configuracion restablecida";
            }
            else if (debugSel == 7 && (activar || izquierda || derecha)) {
                estados.volverAlMenu();
                return;
            }
        }
    }
}

// Tienda: solo se acepta 1, 2, 3 (una unica eleccion) y Q/Esc para salir.
void GameEngine::procesarTienda(const std::vector<Comando>& cmds) {
    for (size_t i = 0; i < cmds.size(); i++) {
        const Comando& c = cmds[i];
        if (c.accion == SALIR) {
            salir = true;
            return;
        }
        int opcion = -1;
        if (c.accion == ELEGIR1) opcion = 0;
        else if (c.accion == ELEGIR2) opcion = 1;
        else if (c.accion == ELEGIR3) opcion = 2;
        if (opcion < 0) continue;
        if (tienda.elegir(opcion, efectos)) {
            audio.mejora();
            jugador.aplicarMejoras(efectos);
            tienda.cerrar();
            estados.cerrarTienda();
            return;                 // ignora los comandos que quedan en el cuadro
        }
    }
}

// Logica de un cuadro, siempre en este orden: (1) comandos al jugador, (2) actualizar
// y mover entidades (3) colisiones (4) eliminar muertos y recoger corazones,
// (5) pedir la siguiente oleada. Si el jugador murio pasa a fin de partida.
void GameEngine::logica(const std::vector<Comando>& cmds) {
    jugador.leerComandos(cmds);
    actualizarEscudo();
    actualizarEntidades();
    bool murio = revisarColisiones();
    limpiarMuertos();
    recogerCorazones();
    pedirOleada();
    if (murio) estados.derrota();
}

// Jugador movimientos y acciones de los enemigos (con la funcion para crear proyectiles) y movimiento de enemigos y proyectiles.
void GameEngine::actualizarEntidades() {
    jugador.actualizar();
    if (jugador.inicioAtaque()) audio.ataque();
    auto disparar = [this](int32_t x, int32_t y, int32_t vx, int32_t vy) {
        // Solo se dispara cuando el arquero, el mago o el jefe crean el proyectil.
        if (Proyectiles::crear(proyectiles, x, y, vx, vy)) audio.disparo();
    };
    // La velocidad de los enemigos sube con la oleada. Purgatorio escala mas
    // rapido (hasta 110 niveles = 2.7x); Historia conserva el tope original (60 = 1.94x).
    // El calculo usa 64 bits y se acota antes de pasarlo a int: oleadas enormes
    // no desbordan ni vuelven locos a los enemigos.
    long long oActual = oleadas.oleadaActualLL();
    long long nivelLL = (modo == MODO_PURGATORIO)
        ? std::min<long long>(110, oActual * 3 / 2)
        : std::min<long long>(60, oActual);
    Enemigos::actualizar(enemigos, jugador.pos, disparar, (int)nivelLL);
    Jefe::actualizar(enemigos, jugador.pos, disparar, [this]() { colocarBomba(); });
    // Cada jefe tiene su IA modular; con varios jefes a la vez, cada una recorre
    // solo las entidades de su tipo y conserva sus propios temporizadores.
    if (jefesEncuentro[JEFE_SERPIENTE] && serpiente.activa) serpiente.actualizar(arena, jugador.pos);
    if (jefesEncuentro[JEFE_COPIA]) Copia::actualizar(enemigos, jugador.pos);
    if (jefesEncuentro[JEFE_MIMICO]) Mimico::actualizar(enemigos, arena, jugador.pos, disparar);
    if (jefesEncuentro[JEFE_ROBOT]) Robot::actualizar(enemigos, avisos, arena, jugador.pos, disparar);
    Enemigos::mover(enemigos);
    Proyectiles::mover(proyectiles);
    actualizarBombas();
    actualizarMuros();
    actualizarAvisos();
}

// Avisos (marcas de teletransporte): cuentan atras y desaparecen.
void GameEngine::actualizarAvisos() {
    for (uint32_t i = 0; i < avisos.n;) {
        if (--avisos.espera[i] <= 0) avisos.eliminar(i);
        else i++;
    }
}

// Muros hostiles del jefe final: rebotan en los bordes de la arena y disparan al
// jugador cada MURO_DISPARO cuadros. No son paredes de la cuadricula: son
// entidades, asi que el jugador nunca queda atrapado entre ellas.
void GameEngine::actualizarMuros() {
    for (uint32_t i = 0; i < muros.n; i++) {
        int32_t* p = &muros.pos[2 * i];
        int32_t* v = &muros.vel[2 * i];
        int32_t nx = p[0] + v[0];
        int32_t ny = p[1] + v[1];
        int cx = aCelda(nx), cy = aCelda(ny);
        // Si el muro (2 celdas de ancho) saliera del area o tocara una pared de la
        // arena, se invierte el eje correspondiente. Nada se sale del buffer.
        if (arena.esPared(cx, cy) || arena.esPared(cx + 1, cy) || cx < 1 || cx + 1 > ARENA_W - 2)
            v[0] = -v[0];
        else
            p[0] = nx;
        if (arena.esPared(aCelda(p[0]), aCelda(ny)) || cy < 1 || cy > ARENA_H - 2)
            v[1] = -v[1];
        else
            p[1] = ny;
        muros.prev[2 * i] = p[0];
        muros.prev[2 * i + 1] = p[1];

        if (muros.espera[i] > 0) muros.espera[i]--;
        if (muros.espera[i] == 0 && jefesEncuentro[JEFE_JUEGO] && !jefesAbatidos[JEFE_JUEGO]) {
            int32_t ox = p[0] + aFijo(1), oy = p[1];
            int64_t dx = (int64_t)jugador.pos[0] - ox, dy = (int64_t)jugador.pos[1] - oy;
            int64_t m = std::max<int64_t>(std::abs(dx), 2 * std::abs(dy));
            if (m > 0) {
                int32_t vx = (int32_t)(dx * VEL_PROY_X / m);
                int32_t vy = (int32_t)(dy * VEL_PROY_X / m);
                if (Proyectiles::crear(proyectiles, ox, oy, vx, vy)) audio.disparo();
            }
            muros.espera[i] = MURO_DISPARO + std::rand() % 40;
        }
    }
}

// Aleja y aturde a un enemigo que acaba de tocar al jugador.
void GameEngine::empujarEnemigo(uint32_t j) {
    int32_t dx = enemigos.pos[2 * j] - jugador.pos[0];
    int32_t dy = enemigos.pos[2 * j + 1] - jugador.pos[1];
    int64_t m = std::max<int64_t>(std::abs(dx), 2 * (int64_t)std::abs(dy));
    if (m == 0) {
        dx = (std::rand() & 1) ? 1 : -1;
        dy = 0;
        m = 1;
    }
    int32_t px = (int32_t)((int64_t)dx * aFijo(efectos.empujeCeldas) / m);
    int32_t py = (int32_t)((int64_t)dy * aFijo(efectos.empujeCeldas) / m);
    CollisionDetector::desplazarSinPared(arena, &enemigos.pos[2 * j], &enemigos.prev[2 * j], px, py);
    Enemigos::aturdir(enemigos, j, efectos.aturdirCuadros);
}

// Escudo de emergencia: mientras no esta listo, la recarga baja un cuadro por cuadro
// (solo corre con la logica, asi que la tienda y la pausa la congelan).
void GameEngine::actualizarEscudo() {
    if (!efectos.escudo || efectos.escudoListo) return;
    if (--efectos.escudoTimer <= 0) {
        efectos.escudoListo = true;
        efectos.escudoTimer = 0;
    }
}

// Dano de los golpes enemigos: 1 en Historia; en Purgatorio sube con la oleada.
int GameEngine::danoEnemigo() const {
    if (modo != MODO_PURGATORIO) return 1;
    long long o = oleadas.oleadaActualLL();
    if (o >= PURG_DANO3_OLEADA) return 3;
    if (o >= PURG_DANO2_OLEADA) return 2;
    return 1;
}

// Unico punto donde el jugador recibe dano (enemigos, jefes, proyectiles,
// explosiones y muros pasan por aqui): si el escudo lo bloquea o la
// invulnerabilidad lo impide, no suena el efecto de herido. Con vida infinita
// no se descuenta vida ni se gasta el escudo.
bool GameEngine::danoAlJugador() {
    if (jugador.vidaInfinita) return false;
    if (escudoAbsorbe()) return false;
    bool murio = jugador.recibirDano(danoEnemigo());
    if (jugador.danoAplicado()) audio.dano();
    return murio;
}

// Si el escudo esta listo, absorbe el golpe entrante, empieza a recargar y deja al
// jugador con la invulnerabilidad normal para que el mismo enemigo no le pegue otra vez.
bool GameEngine::escudoAbsorbe() {
    if (!efectos.escudo || !efectos.escudoListo) return false;
    efectos.escudoListo = false;
    efectos.escudoTimer = ESCUDO_RECARGA;
    jugador.inmune = efectos.inmuneCuadros;
    return true;
}

// Paredes (frenan al jugador y a los enemigos, destruyen proyectiles) y tres
// comparaciones de rectangulos: jugador-enemigos (dano al jugador si no es
// invulnerable), zona de golpe-enemigos (dano y parpadeo) y proyectiles-jugador
// (dano y el proyectil desaparece) Devuelve true si el jugador murio.
bool GameEngine::revisarColisiones() {

    CollisionDetector::frenarContraPared(arena, jugador.pos, jugador.prev);
    for (uint32_t i = 0; i < enemigos.n; i++) {
        int t = enemigos.tipo[i];
        if (t == CORAZON_JUEGO) continue;           // el corazon no se mueve
        if (t == JEFE)
            CollisionDetector::frenarContraPared2x2(arena, &enemigos.pos[2 * i], &enemigos.prev[2 * i]);
        else
            CollisionDetector::frenarContraPared(arena, &enemigos.pos[2 * i], &enemigos.prev[2 * i]);
    }
    for (uint32_t i = 0; i < proyectiles.n; i++) {
        if (arena.esPared(aCelda(proyectiles.pos[2 * i]), aCelda(proyectiles.pos[2 * i + 1])))
            proyectiles.vida[i] = 0;
    }

    bool murio = false;
    Rect rj = jugador.rect();
    Rect re[MAX_ENT];
    Rect rp[MAX_ENT];
    for (uint32_t i = 0; i < enemigos.n; i++) re[i] = enemigos.rect(i);
    for (uint32_t i = 0; i < proyectiles.n; i++) rp[i] = proyectiles.rect(i);

    if (enemigos.n > 0) {
        const uint8_t* res = colisionador.comparar(&rj, 1, re, enemigos.n);
        bool hayContacto = false;
        for (uint32_t j = 0; j < enemigos.n; j++)
            if (res[j] && enemigos.vida[j] > 0 && enemigos.tipo[j] != CORAZON_JUEGO) hayContacto = true;
        if (hayContacto && jugador.inmune == 0) {
            if (danoAlJugador()) murio = true;
            // Los jefes no se empujan: su posicion la controla su IA.
            for (uint32_t j = 0; j < enemigos.n; j++)
                if (res[j] && enemigos.vida[j] > 0 && !esTipoJefe(enemigos.tipo[j]))
                    empujarEnemigo(j);
            for (uint32_t i = 0; i < enemigos.n; i++) re[i] = enemigos.rect(i);
        }
    }

    if (jugador.golpeActivo() && enemigos.n > 0) {
        Rect z = jugador.zonaGolpe();
        const uint8_t* res = colisionador.comparar(&z, 1, re, enemigos.n);
        for (uint32_t j = 0; j < enemigos.n; j++)
            if (res[j] && arena.lineaLibre(aCelda(jugador.pos[0]), aCelda(jugador.pos[1]),
                aCelda(enemigos.pos[2 * j]), aCelda(enemigos.pos[2 * j + 1]))) {
                int t = enemigos.tipo[j];
                bool golpeValido = enemigos.inmune[j] == 0 && enemigos.vida[j] > 0;
                if (!golpeValido) continue;

                // Golpear una copia del mago mimico la revienta y da ventaja al
                // jefe: una rafaga de disparos y un clon mas rapido.
                if (t == MIMICO && enemigos.aux[j] != 1) {
                    enemigos.vida[j] = 0;
                    for (int k = -1; k <= 1; k++) {
                        int32_t tx = jugador.pos[0] + k * aFijo(2);
                        dispararHacia([this](int32_t x, int32_t y, int32_t vx, int32_t vy) {
                            if (Proyectiles::crear(proyectiles, x, y, vx, vy)) audio.disparo();
                        }, enemigos.pos[2 * j], enemigos.pos[2 * j + 1], tx, jugador.pos[1]);
                    }
                    for (uint32_t q = 0; q < enemigos.n; q++)
                        if (enemigos.tipo[q] == MIMICO && enemigos.aux[q] == 1)
                            enemigos.fase[q] = std::min(enemigos.fase[q], 60);
                    continue;
                }

                Enemigos::recibirDano(enemigos, j, efectos.danoEspada);
                // El jefe original suelta un corazon al recibir dano.
                if (t == JEFE && std::rand() % 100 < PROB_CORAZON_JEFE)
                    soltarCorazon(enemigos.pos[2 * j], enemigos.pos[2 * j + 1]);
            }
    }

    // Golpe a la serpiente: cualquier segmento del cuerpo es valido, pero solo
    // cuenta uno por ataque (la inmunidad corta evita dano multiple por cuadro).
    if (jugador.golpeActivo() && serpiente.activa) {
        Rect segs[SERPIENTE_HISTORIAL];
        int ns = 0;
        serpiente.rects(segs, ns);
        if (ns > 0) {
            Rect z = jugador.zonaGolpe();
            uint8_t hb[SERPIENTE_HISTORIAL] = {};
            colisiones(&z, 1, segs, (uint32_t)ns, hb);
            int jx = aCelda(jugador.pos[0]), jy = aCelda(jugador.pos[1]);
            bool toca = false;
            for (int k = 0; k < ns; k++)
                if (hb[k] && arena.lineaLibre(jx, jy, segs[k].x, segs[k].y)) { toca = true; break; }
            if (toca && serpiente.inmune == 0) {
                serpiente.vida -= efectos.danoEspada;
                serpiente.inmune = INMUNE_ENEMIGO;
                serpiente.parpadeo = PARPADEO_CUADROS;
                if (serpiente.vida <= 0) {
                    serpiente.vida = 0;
                    serpiente.activa = false;
                    if (jefesEncuentro[JEFE_SERPIENTE]) jefesAbatidos[JEFE_SERPIENTE] = true;
                }
            }
        }
    }

    // Contacto con el cuerpo de la serpiente: cualquier segmento hace dano.
    if (serpiente.activa && jugador.inmune == 0) {
        Rect segs[SERPIENTE_HISTORIAL];
        int ns = 0;
        serpiente.rects(segs, ns);
        if (ns > 0) {
            uint8_t hb[SERPIENTE_HISTORIAL] = {};
            colisiones(&rj, 1, segs, (uint32_t)ns, hb);
            for (int k = 0; k < ns; k++)
                if (hb[k]) { if (danoAlJugador()) murio = true; break; }
        }
    }

    // Muros hostiles: son peligros moviles, no bloquean el paso.
    if (muros.n > 0 && jugador.inmune == 0) {
        Rect rm[MAX_MUROS];
        for (uint32_t i = 0; i < muros.n; i++)
            rm[i] = Rect{ aCelda(muros.pos[2 * i]), aCelda(muros.pos[2 * i + 1]), MURO_ANCHO, 1 };
        uint8_t toca[MAX_MUROS] = {};
        colisiones(&rj, 1, rm, muros.n, toca);
        for (uint32_t i = 0; i < muros.n; i++)
            if (toca[i]) { if (danoAlJugador()) murio = true; break; }
    }

    if (proyectiles.n > 0) {
        const uint8_t* res = colisionador.comparar(rp, proyectiles.n, &rj, 1);
        for (uint32_t i = 0; i < proyectiles.n; i++) {
            if (res[i] && proyectiles.vida[i] > 0) {
                // Mientras el jugador ya es invulnerable el disparo se pierde, pero no gasta el escudo.
                if (jugador.inmune == 0 && danoAlJugador()) murio = true;
                proyectiles.vida[i] = 0;
            }
        }
    }

    // Explosiones de bombas: cuadrado de radio BOMBA_RADIO alrededor de la bomba.
    for (uint32_t i = 0; i < bombas.n; i++) {
        if (bombas.estado[i] != 1) continue;
        Rect rb{ aCelda(bombas.pos[2 * i]) - BOMBA_RADIO, aCelda(bombas.pos[2 * i + 1]) - BOMBA_RADIO,
                 2 * BOMBA_RADIO + 1, 2 * BOMBA_RADIO + 1 };
        uint8_t toca = 0;
        colisiones(&rj, 1, &rb, 1, &toca);
        if (toca && jugador.inmune == 0 && danoAlJugador()) murio = true;
    }
    return murio;
}

// Elimina enemigos y proyectiles sin vida al final del cuadro cada enemigo da 10 puntos y puede soltar un corazon.
void GameEngine::limpiarMuertos() {
    for (uint32_t i = 0; i < enemigos.n;) {
        if (enemigos.vida[i] <= 0) {
            int t = enemigos.tipo[i];
            if (t == JEFE || t == COPIA || t == ROBOT) {
                puntaje += 1000;           // los jefes solo sueltan corazon al ser golpeados
                int id = idJefeDeTipo(t);
                if (id >= 0 && jefesEncuentro[id]) jefesAbatidos[id] = true;
            }
            else if (t == MIMICO) {
                if (enemigos.aux[i] == 1) {
                    puntaje += 1000;
                    if (jefesEncuentro[JEFE_MIMICO]) jefesAbatidos[JEFE_MIMICO] = true;
                }
                // Copia descartable: desaparece sin puntos ni aviso al jefe.
            }
            else if (t == CORAZON_JUEGO) {
                puntaje += 5000;
                corazonRoto = true;
                if (jefesEncuentro[JEFE_JUEGO]) jefesAbatidos[JEFE_JUEGO] = true;
            }
            else {
                puntaje += 10;
                if (std::rand() % 100 < PROB_CORAZON)
                    soltarCorazon(enemigos.pos[2 * i], enemigos.pos[2 * i + 1]);
            }
            enemigos.eliminar(i);
        }
        else {
            i++;
        }
    }
    for (uint32_t i = 0; i < proyectiles.n;) {
        if (proyectiles.vida[i] <= 0) proyectiles.eliminar(i);
        else i++;
    }
}

// Crea un corazon en la celda del enemigo (ocupa 2 columnas: "<3") su vida util es VIDA_CORAZON cuadros.
void GameEngine::soltarCorazon(int32_t x, int32_t y) {
    int cx = aCelda(x), cy = aCelda(y);
    if (arena.esPared(cx, cy)) arena.libreCerca(cx, cy);
    if (arena.esPared(cx + 1, cy)) cx--;          // el corazon ocupa 2 columnas ("<3")
    if (corazones.agregar(0, 1, aFijo(cx), aFijo(cy), 0, 0))
        corazones.espera[corazones.n - 1] = VIDA_CORAZON;
}

// Cuenta regresiva de cada corazon si el jugador lo toca y tiene la vida incompleta
// le suma 1 de vida y el corazon desaparece Tambien desaparece al agotarse su tiempo.
void GameEngine::recogerCorazones() {
    for (uint32_t i = 0; i < corazones.n;) {
        if (corazones.espera[i] > 0) corazones.espera[i]--;
        bool tomado = false;
        if (corazones.espera[i] > 0 && jugador.vida < jugador.vidaMax) {
            Rect rc{ aCelda(corazones.pos[2 * i]), aCelda(corazones.pos[2 * i + 1]), 2, 1 };
            Rect rj = jugador.rect();
            uint8_t toca = 0;
            colisiones(&rj, 1, &rc, 1, &toca);     // misma rutina de colisiones del juego
            if (toca) {
                jugador.vida += efectos.curacionCorazon;
                if (jugador.vida > jugador.vidaMax) jugador.vida = jugador.vidaMax;
                tomado = true;
            }
        }
        if (tomado || corazones.espera[i] <= 0) corazones.eliminar(i);
        else i++;
    }
}

// Si no quedan enemigos: la primera vez cambia de mapa y espera 45 cuadros despues
// lanza la siguiente oleada. Cada RONDAS_POR_TIENDA rondas completadas se abre la
// tienda: como el estado pasa a E_TIENDA, esta funcion deja de correr y la espera de
// 45 cuadros queda congelada hasta que el jugador elija su mejora.
void GameEngine::pedirOleada() {
    // Durante un jefe no hay oleadas normales: el jefe avisa cuando cae.
    if (jefeActivo) {
        if (jefesEncuentro[JEFE_JUEGO]) {
            if (corazonRoto && !partidaGanada) iniciarCineFinal();
            return;
        }
        if (todosJefesAbatidos()) terminarJefe();
        return;
    }
    if (!oleadas.terminada(enemigos.n)) return;
    if (!esperando) {
        esperando = true;
        long long oleada = oleadas.oleadaActualLL();
        // Purgatorio: la espera entre oleadas se acorta con el tiempo (con tope).
        pausaOleada = (modo == MODO_PURGATORIO)
            ? std::max(10, 45 - (int)std::min<long long>(oleada / 2, 35)) : 45;
        proyectiles.n = 0;
        rondasCompletadas++;
        int ids[MAX_JEFES_SIMULTANEOS];
        int n = 0;
        if (modo == MODO_PURGATORIO) {
            if (oleada > 0 && oleada % HITO_JEFE_PURGATORIO == 0)
                elegirJefesPurgatorio(oleada, ids, n);
        }
        else {
            elegirJefesEncuentro(oleada, ids, n);
        }
        if (n > 0) {
            iniciarEncuentroJefes(ids, n);
            return;
        }
        siguienteMapa();
        if (rondasCompletadas % RONDAS_POR_TIENDA == 0 && tienda.abrir())
            estados.abrirTienda();
    }
    else if (--pausaOleada <= 0) {
        oleadas.lanzar(arena, aCelda(jugador.pos[0]), aCelda(jugador.pos[1]),
            [this](int tipo, int vida, int32_t x, int32_t y) {
                return Enemigos::agregar(enemigos, tipo, vida, x, y);
            });
        esperando = false;
    }
}

// Devuelve el JefeId que corresponde a esta oleada, o -1. Un jefe ya vencido
// nunca vuelve a aparecer (el registro jefesVencidos lo impide). El Juego solo se
// desbloquea cuando los cinco jefes anteriores estan marcados como vencidos.
int GameEngine::jefeParaOleada(long long oleada) const {
    for (int i = 0; i < NUM_JEFES; i++) {
        if (jefesVencidos[i]) continue;
        if (oleada != HITOS_JEFE[i]) continue;
        if (i == JEFE_JUEGO) {
            for (int k = 0; k < JEFE_JUEGO; k++)
                if (!jefesVencidos[k]) return -1;
        }
        return i;
    }
    return -1;
}

// Historia: arma el encuentro de esta oleada. El jefe del hito es obligatorio;
// desde ciertas oleadas puede venir con 1 o 2 acompanantes ya vencidos. El jefe
// final nunca comparte escenario.
void GameEngine::elegirJefesEncuentro(long long oleada, int* ids, int& n) {
    n = 0;
    int prim = jefeParaOleada(oleada);
    if (prim < 0) return;
    ids[n++] = prim;
    if (prim == JEFE_JUEGO) return;
    if (oleada < HIST_OLEADA_DOBLE_MIN || n >= MAX_JEFES_SIMULTANEOS) return;
    if (std::rand() % 100 >= HIST_PROB_DOBLE) return;
    int cand[NUM_JEFES];
    int nc = 0;
    for (int i = 0; i < JEFE_JUEGO; i++)
        if (i != prim && jefesVencidos[i]) cand[nc++] = i;
    if (nc == 0) return;
    int pick = cand[std::rand() % nc];
    ids[n++] = pick;
    if (oleada < HIST_OLEADA_TRIPLE_MIN || n >= MAX_JEFES_SIMULTANEOS) return;
    if (std::rand() % 100 >= HIST_PROB_TRIPLE) return;
    int cand2[NUM_JEFES];
    int nc2 = 0;
    for (int k = 0; k < nc; k++)
        if (cand[k] != pick) cand2[nc2++] = cand[k];
    if (nc2 > 0) ids[n++] = cand2[std::rand() % nc2];
}

// Purgatorio: jefe al azar entre los 5 normales (nunca el jefe final), sin
// repetir el de la ronda anterior. La probabilidad de acompanantes sube con la
// oleada y hay un tope de MAX_JEFES_SIMULTANEOS.
void GameEngine::elegirJefesPurgatorio(long long oleada, int* ids, int& n) {
    n = 0;
    int prim = std::rand() % POOL_JEFES_PURGATORIO;
    if (prim == ultimoJefePurg && POOL_JEFES_PURGATORIO > 1)
        prim = (prim + 1 + std::rand() % (POOL_JEFES_PURGATORIO - 1)) % POOL_JEFES_PURGATORIO;
    ultimoJefePurg = prim;
    ids[n++] = prim;

    long long oleadaAcotada = std::min<long long>(oleada, WAVE_MAX);
    int probDoble = (int)std::min<long long>(PURG_PROB_DOBLE_MAX,
        PURG_PROB_DOBLE_BASE + oleadaAcotada * PURG_PROB_DOBLE_INC);
    if (n >= MAX_JEFES_SIMULTANEOS) return;
    if (std::rand() % 100 >= probDoble) return;
    int cand[POOL_JEFES_PURGATORIO];
    int nc = 0;
    for (int i = 0; i < POOL_JEFES_PURGATORIO; i++)
        if (i != ids[0]) cand[nc++] = i;
    if (nc == 0) return;
    int pick = cand[std::rand() % nc];
    ids[n++] = pick;

    if (oleada < PURG_OLEADA_TRIPLE || n >= MAX_JEFES_SIMULTANEOS) return;
    int prob3 = (int)std::min<long long>(PURG_PROB_TRIPLE_MAX,
        PURG_PROB_TRIPLE_BASE + (oleadaAcotada - PURG_OLEADA_TRIPLE) * PURG_PROB_TRIPLE_INC);
    if (std::rand() % 100 >= prob3) return;
    int cand2[POOL_JEFES_PURGATORIO];
    int nc2 = 0;
    for (int k = 0; k < nc; k++)
        if (cand[k] != pick) cand2[nc2++] = cand[k];
    if (nc2 > 0) ids[n++] = cand2[std::rand() % nc2];
}

// Menu debug: arma el encuentro elegido reutilizando los mismos JefeId y el
// mismo iniciarEncuentroJefes() del juego normal.
void GameEngine::elegirJefesDebug(int* ids, int& n) {
    n = 0;
    if (configDebug.encuentro == ENC_SELECCION) {
        for (int i = 0; i < NUM_JEFES && n < MAX_JEFES_SIMULTANEOS; i++) {
            if (!configDebug.jefes[i]) continue;
            ids[n++] = i;
            if (!configDebug.simultaneo) break;
        }
    }
    else if (configDebug.encuentro == ENC_ALEATORIO) {
        ids[n++] = std::rand() % NUM_JEFES;
    }
    else if (configDebug.encuentro == ENC_ALEATORIO_MULTI) {
        if (!configDebug.simultaneo || MAX_JEFES_SIMULTANEOS <= 1) {
            ids[n++] = std::rand() % NUM_JEFES;
            return;
        }
        int pool[NUM_JEFES];
        int np = 0;
        for (int i = 0; i < NUM_JEFES; i++)
            if (i != JEFE_JUEGO) pool[np++] = i;
        for (int i = 0; i < np; i++) {
            int j = i + std::rand() % (np - i);
            std::swap(pool[i], pool[j]);
        }
        int deseados = 2 + std::rand() % 2;
        if (deseados > MAX_JEFES_SIMULTANEOS) deseados = MAX_JEFES_SIMULTANEOS;
        if (deseados > np) deseados = np;
        for (int i = 0; i < deseados; i++) ids[n++] = pool[i];
    }
}

bool GameEngine::todosJefesAbatidos() const {
    if (numJefesEncuentro == 0) return false;
    for (int i = 0; i < NUM_JEFES; i++)
        if (jefesEncuentro[i] && !jefesAbatidos[i]) return false;
    return true;
}

// Escala de vida de los jefes en Purgatorio (Historia siempre 100%).
int GameEngine::pctVidaJefe() const {
    if (modo != MODO_PURGATORIO) return 100;
    long long o = std::min<long long>(oleadas.oleadaActualLL(), WAVE_MAX);
    long long pct = PURG_VIDA_JEFE_BASE + o * PURG_VIDA_JEFE_POR_OLEADA;
    if (pct > PURG_VIDA_JEFE_MAX) pct = PURG_VIDA_JEFE_MAX;
    return (int)pct;
}

// Prepara la arena y TODOS los jefes del encuentro, conservando vida y mejoras
// del jugador y limpiando lo que hubiera del encuentro anterior.
void GameEngine::iniciarEncuentroJefes(const int* ids, int n) {
    jefeActivo = true;
    corazonRoto = false;
    esperando = false;
    pausaOleada = 0;
    mapa = -1;
    enemigos.n = 0;
    proyectiles.n = 0;
    corazones.n = 0;
    bombas.n = 0;
    muros.n = 0;
    avisos.n = 0;
    serpiente.activa = false;
    numJefesEncuentro = 0;
    for (int i = 0; i < NUM_JEFES; i++) {
        jefesEncuentro[i] = false;
        jefesAbatidos[i] = false;
        vidaMaxJefe[i] = 0;
    }

    // El jefe original solo conserva su arena con obstaculos; los demas jefes y
    // cualquier encuentro multiple usan solo el borde para no quedar trabados.
    if (n == 1 && ids[0] == JEFE_ORIGINAL) {
        if (!arena.cargar("boss.txt")) arena.generarSoloBordes();
    }
    else {
        arena.generarSoloBordes();
    }

    int px = ARENA_W / 2, py = ARENA_H - 4;
    arena.libreCerca(px, py);
    jugador.pos[0] = jugador.prev[0] = aFijo(px);
    jugador.pos[1] = jugador.prev[1] = aFijo(py);
    jugador.vel[0] = jugador.vel[1] = 0;
    jugador.inmune = INMUNE_JUGADOR;

    int pct = pctVidaJefe();
    for (int k = 0; k < n && k < MAX_JEFES_SIMULTANEOS; k++) {
        int id = ids[k];
        if (id < 0 || id >= NUM_JEFES) continue;
        if (id == JEFE_JUEGO) {
            iniciarJuegoFinal();
            return;
        }
        // Puntos de aparicion separados para que los jefes no nazcan juntos.
        int sx, sy;
        if (k == 0) { sx = ARENA_W / 2; sy = 4; }
        else if (k == 1) { sx = ARENA_W / 4; sy = 5; }
        else { sx = ARENA_W * 3 / 4; sy = 5; }

        jefesEncuentro[id] = true;
        jefesAbatidos[id] = false;
        numJefesEncuentro++;
        switch (id) {
        case JEFE_ORIGINAL: {
            int cx = sx - 1, cy = sy;
            Jefe::agregar(enemigos, aFijo(cx), aFijo(cy));
            int idx = (int)enemigos.n - 1;
            if (idx >= 0) {
                enemigos.vida[idx] = enemigos.vida[idx] * pct / 100;
                if (enemigos.vida[idx] < 1) enemigos.vida[idx] = 1;
                vidaMaxJefe[id] = enemigos.vida[idx];
            }
            break;
        }
        case JEFE_SERPIENTE: {
            int hx = sx, hy = std::min(sy + 2, ARENA_H / 2);
            serpiente.reiniciar(hx, hy, DERECHA);
            serpiente.vida = serpiente.vidaMax = std::max(1, VIDA_SERPIENTE * pct / 100);
            vidaMaxJefe[id] = serpiente.vidaMax;
            break;
        }
        case JEFE_COPIA: {
            int cx = sx, cy = sy;
            arena.libreCerca(cx, cy);
            Copia::agregar(enemigos, aFijo(cx), aFijo(cy));
            int idx = (int)enemigos.n - 1;
            if (idx >= 0) {
                enemigos.vida[idx] = enemigos.vida[idx] * pct / 100;
                if (enemigos.vida[idx] < 1) enemigos.vida[idx] = 1;
                vidaMaxJefe[id] = enemigos.vida[idx];
            }
            break;
        }
        case JEFE_MIMICO: {
            int cx = sx, cy = sy;
            arena.libreCerca(cx, cy);
            Mimico::agregar(enemigos, aFijo(cx), aFijo(cy));
            int idx = (int)enemigos.n - 1;
            if (idx >= 0) {
                enemigos.vida[idx] = enemigos.vida[idx] * pct / 100;
                if (enemigos.vida[idx] < 1) enemigos.vida[idx] = 1;
                vidaMaxJefe[id] = enemigos.vida[idx];
            }
            Mimico::clonar(enemigos, arena);
            break;
        }
        case JEFE_ROBOT: {
            int cx = sx, cy = sy;
            arena.libreCerca(cx, cy);
            Robot::agregar(enemigos, aFijo(cx), aFijo(cy));
            int idx = (int)enemigos.n - 1;
            if (idx >= 0) {
                enemigos.vida[idx] = enemigos.vida[idx] * pct / 100;
                if (enemigos.vida[idx] < 1) enemigos.vida[idx] = 1;
                vidaMaxJefe[id] = enemigos.vida[idx];
            }
            break;
        }
        default:
            break;
        }
    }
    if (numJefesEncuentro == 0) jefeActivo = false;
}

// Encuentro vencido: en Historia se registran las derrotas, se limpian las
// amenazas y las oleadas normales continuan desde la misma oleada + 1.
// En Purgatorio no se registran jefes vencidos: pueden volver a salir.
void GameEngine::terminarJefe() {
    for (int i = 0; i < NUM_JEFES; i++) {
        if (jefesEncuentro[i] && modo == MODO_HISTORIA) jefesVencidos[i] = true;
        jefesEncuentro[i] = false;
        jefesAbatidos[i] = false;
        vidaMaxJefe[i] = 0;
    }
    numJefesEncuentro = 0;
    jefeActivo = false;
    serpiente.activa = false;
    enemigos.n = 0;
    proyectiles.n = 0;
    corazones.n = 0;
    bombas.n = 0;
    muros.n = 0;
    avisos.n = 0;
    esperando = true;
    pausaOleada = (modo == MODO_PURGATORIO)
        ? std::max(20, 60 - (int)std::min<long long>(oleadas.oleadaActualLL() / 2, 40)) : 60;
    estados.forzarJugando();
    siguienteMapa();
}

// Vida actual y maxima de un jefe del encuentro (para el HUD).
bool GameEngine::vidaDeJefe(int id, int& vida, int& vidaMax) const {
    vida = 0;
    vidaMax = 0;
    if (id < 0 || id >= NUM_JEFES || !jefesEncuentro[id] || jefesAbatidos[id]) return false;
    if (id == JEFE_SERPIENTE) {
        if (!serpiente.activa) return false;
        vida = serpiente.vida;
        vidaMax = serpiente.vidaMax;
        return true;
    }
    int buscado = CORAZON_JUEGO;
    switch (id) {
    case JEFE_ORIGINAL: buscado = JEFE; break;
    case JEFE_COPIA:    buscado = COPIA; break;
    case JEFE_MIMICO:   buscado = MIMICO; break;
    case JEFE_ROBOT:    buscado = ROBOT; break;
    default:            buscado = CORAZON_JUEGO; break;
    }
    for (uint32_t i = 0; i < enemigos.n; i++) {
        if (enemigos.tipo[i] != buscado) continue;
        if (buscado == MIMICO && enemigos.aux[i] != 1) continue;   // solo el real
        if (enemigos.vida[i] <= 0) continue;
        vida = enemigos.vida[i];
        vidaMax = vidaMaxJefe[id] > 0 ? vidaMaxJefe[id] : enemigos.vida[i];
        return true;
    }
    return false;
}

// Lineas exactas del jefe final (no se reescriben ni se censuran).
static const char* LINEAS_LLEGADA[4] = {
    "So you've made it.",
    "Didn't think you would make it here.",
    "After all...",
    "The quickest way to end a story is to KILL IT'S CREATOR!"
};
static const char* LINEAS_FINAL[4] = {
    "well done...",
    "But today I ain't the only one dying",
    "tell me something... june",
    "aren't you a part of this story as well?"
};

// El Juego: misma arena con bordes, pero todo se prepara para el cine de llegada.
// El corazon y los muros aparecen recien cuando termina el dialogo.
void GameEngine::iniciarJuegoFinal() {
    jefeActivo = true;
    jefesEncuentro[JEFE_JUEGO] = true;
    jefesAbatidos[JEFE_JUEGO] = false;
    jefesAbatidos[JEFE_ORIGINAL] = jefesAbatidos[JEFE_SERPIENTE] = jefesAbatidos[JEFE_COPIA] = false;
    jefesAbatidos[JEFE_MIMICO] = jefesAbatidos[JEFE_ROBOT] = false;
    numJefesEncuentro = 1;
    vidaMaxJefe[JEFE_JUEGO] = VIDA_CORAZON_JUEGO;
    corazonRoto = false;
    esperando = false;
    pausaOleada = 0;
    mapa = -1;
    arena.generarSoloBordes();
    enemigos.n = 0;
    proyectiles.n = 0;
    corazones.n = 0;
    bombas.n = 0;
    muros.n = 0;
    avisos.n = 0;
    serpiente.activa = false;

    int px = ARENA_W / 2, py = ARENA_H - 4;
    jugador.pos[0] = jugador.prev[0] = aFijo(px);
    jugador.pos[1] = jugador.prev[1] = aFijo(py);
    jugador.vel[0] = jugador.vel[1] = 0;
    jugador.inmune = INMUNE_JUGADOR;

    rojoBorde = 0;
    cineFase = 0;
    cineTimer = 0;
    cineLinea = 0;
    estados.iniciarCine();
}

// El corazon llego a 0: se apagan todas las amenazas y empieza la despedida.
// El final solo se dispara una vez por partida (partidaGanada).
void GameEngine::iniciarCineFinal() {
    if (cineFase >= 0 || partidaGanada) return;
    corazonRoto = false;
    enemigos.n = 0;
    proyectiles.n = 0;
    corazones.n = 0;
    bombas.n = 0;
    muros.n = 0;
    avisos.n = 0;
    cineFase = 1;
    cineTimer = 0;
    cineLinea = 0;
    rojoBorde = 100;
    estados.iniciarCine();
}

// Avance del cine: fundido de bordes a rojo y una linea de dialogo por vez. Al
// terminar la llegada aparece el corazon; al terminar la despedida se apaga el
// juego por completo (esa es la intencion narrativa, no hay menu posterior).
void GameEngine::actualizarCine() {
    if (cineFase < 0) return;
    cineTimer++;

    int rojo = cineTimer * 100 / CINE_FUNDIDO;
    if (rojo > 100) rojo = 100;
    if (rojo > rojoBorde) rojoBorde = rojo;

    const int n = 4;
    int t = cineTimer - CINE_ENTRADA;
    if (t < 0) { cineLinea = 0; return; }
    int l = t / CINE_LINEA;
    if (l >= n) {
        cineLinea = n - 1;
        if (cineFase == 0) {
            if (t >= n * CINE_LINEA + CINE_ANTES_DEL_COMBATE) {
                // El combate empieza: corazon fijo en el centro y muros hostiles.
                int hx = ARENA_W / 2, hy = ARENA_H / 2;
                enemigos.agregar(CORAZON_JUEGO, VIDA_CORAZON_JUEGO, aFijo(hx), aFijo(hy), 0, 0);
                for (int k = 0; k < MAX_MUROS; k++) {
                    int cx = 0, cy = 0;
                    for (int intento = 0; intento < 200; intento++) {
                        cx = 1 + std::rand() % (ARENA_W - 3);
                        cy = 1 + std::rand() % (ARENA_H - 2);
                        if (!arena.esPared(cx, cy) && !arena.esPared(cx + 1, cy)) break;
                    }
                    int32_t vx = (std::rand() & 1) ? VEL_MURO_X : -VEL_MURO_X;
                    int32_t vy = (std::rand() & 1) ? VEL_MURO_Y : -VEL_MURO_Y;
                    if (muros.agregar(0, 1, aFijo(cx), aFijo(cy), vx, vy))
                        muros.espera[muros.n - 1] = 45 + std::rand() % 60;
                }
                rojoBorde = 100;
                cineFase = -1;
                estados.cerrarCine();
            }
        }
        else if (t >= n * CINE_LINEA + CINE_ANTES_DE_APAGAR) {
            // Cierre de Historia: se apagan las amenazas, se marca la partida como
            // ganada (una sola vez) y se pasa a la pantalla de victoria. Desde
            // ahi ENTER vuelve al menu principal. No se vuelven a lanzar oleadas.
            if (!partidaGanada) {
                partidaGanada = true;
                jefesVencidos[JEFE_JUEGO] = true;
                jefeActivo = false;
                numJefesEncuentro = 0;
                corazonRoto = false;
                for (int i = 0; i < NUM_JEFES; i++) {
                    jefesEncuentro[i] = false;
                    jefesAbatidos[i] = false;
                    vidaMaxJefe[i] = 0;
                }
                enemigos.n = 0;
                proyectiles.n = 0;
                corazones.n = 0;
                bombas.n = 0;
                muros.n = 0;
                avisos.n = 0;
                serpiente.activa = false;
                cineFase = -1;
                estados.victoria();
            }
        }
    }
    else {
        cineLinea = l;
    }
}

// Capa extra: serpiente, muros hostiles y avisos de teletransporte.
void GameEngine::pintarExtras() {
    if (serpiente.activa && ASCIISpriteMgr::visible(serpiente.parpadeo)) {
        for (int k = 0; k < serpiente.celdas; k++)
            render.pintarCaracter(serpiente.cuerpo[k][0], serpiente.cuerpo[k][1],
                                  k == 0 ? 'O' : 'o', k == 0 ? C_ROJO : C_MAGENTA);
    }
    for (uint32_t i = 0; i < muros.n; i++) {
        int cx = aCelda(muros.pos[2 * i]), cy = aCelda(muros.pos[2 * i + 1]);
        for (int d = 0; d < MURO_ANCHO; d++)
            render.pintarCaracter(cx + d, cy, '#', C_ROJO);
    }
    for (uint32_t i = 0; i < avisos.n; i++) {
        if ((avisos.espera[i] / 4) % 2 == 0) continue;
        render.pintarCaracter(aCelda(avisos.pos[2 * i]), aCelda(avisos.pos[2 * i + 1]),
                              '?', C_AMARILLO);
    }
}

// Coloca una bomba en una celda libre, lejos del jugador y del jefe. El limite
// MAX_BOMBAS evita que la arena se sature.
void GameEngine::colocarBomba() {
    if (bombas.n >= MAX_BOMBAS) return;
    int px = aCelda(jugador.pos[0]), py = aCelda(jugador.pos[1]);
    int bx = 0, by = 0;
    bool encontrada = false;
    for (int intento = 0; intento < 80 && !encontrada; intento++) {
        int x = 2 + std::rand() % (ARENA_W - 4);
        int y = 2 + std::rand() % (ARENA_H - 4);
        if (arena.esPared(x, y)) continue;
        if (std::max(std::abs(x - px), 2 * std::abs(y - py)) < 5) continue;
        bool cercaJefe = false;
        for (uint32_t i = 0; i < enemigos.n; i++) {
            if (enemigos.tipo[i] != JEFE) continue;
            int jx = aCelda(enemigos.pos[2 * i]), jy = aCelda(enemigos.pos[2 * i + 1]);
            if (x >= jx - 1 && x <= jx + 2 && y >= jy - 1 && y <= jy + 2) cercaJefe = true;
        }
        if (cercaJefe) continue;
        bool cercaOtra = false;
        for (uint32_t i = 0; i < bombas.n; i++)
            if (aCelda(bombas.pos[2 * i]) == x && aCelda(bombas.pos[2 * i + 1]) == y)
                cercaOtra = true;
        if (cercaOtra) continue;
        bx = x;
        by = y;
        encontrada = true;
    }
    if (!encontrada) return;
    if (bombas.agregar(0, 1, aFijo(bx), aFijo(by), 0, 0))
        bombas.espera[bombas.n - 1] = BOMBA_AVISO;
}

// Avanza el temporizador de cada bomba: aviso -> explosion -> eliminacion.
void GameEngine::actualizarBombas() {
    for (uint32_t i = 0; i < bombas.n;) {
        if (bombas.estado[i] == 0) {
            if (--bombas.espera[i] <= 0) {
                bombas.estado[i] = 1;
                bombas.vida[i] = BOMBA_EXPLOSION;
            }
            i++;
        }
        else if (--bombas.vida[i] <= 0) {
            bombas.eliminar(i);
        }
        else {
            i++;
        }
    }
}

// Elige la musica segun el estado de la partida y aplica el volumen de Opciones.
void GameEngine::actualizarAudio() {
    audio.ajustarVolumen(estados.volumen());
    switch (estados.actual()) {
        case E_MENU:
        case E_OPCIONES:
        case E_CREDITOS:
        case E_PASSWORD:
        case E_DEBUG:
        case E_FIN:
        case E_VICTORIA:
            audio.reproducirMusica(Audio::MUSICA_MENU);
            break;
        case E_JUGANDO:
        case E_PAUSA:
        case E_CINE:
            audio.reproducirMusica(jefeActivo ? Audio::MUSICA_JEFE : Audio::MUSICA_BATALLA);
            break;
        case E_TIENDA:
            audio.reproducirMusica(Audio::MUSICA_TIENDA);
            break;
        case E_BOOT:
            break;                      // el arranque queda en silencio
    }
}

// Arma el cuadro completo en el buffer: menu, o arena + entidades + HUD (y pausa/derrota encima).
void GameEngine::pintar() {
    render.limpiar();
    EstadoPartida e = estados.actual();
    if (e == E_BOOT) {
        HUDManager::boot(render, bootFrame);
    }
    else if (e == E_MENU) {
        HUDManager::menu(render, titulo, estados.seleccionMenu());
    }
    else if (e == E_OPCIONES) {
        HUDManager::opciones(render, estados.seleccionOpciones(), estados.volumen());
    }
    else if (e == E_CREDITOS) {
        HUDManager::creditos(render);
    }
    else if (e == E_PASSWORD) {
        HUDManager::password(render, passwordEntrada, passwordError, passwordCuadro);
    }
    else if (e == E_DEBUG) {
        HUDManager::debugMenu(render, configDebug, debugSeccion, debugSel,
            debugEditandoOleada, debugBufferOleada, debugMensaje, debugCuadro);
    }
    else if (e == E_VICTORIA) {
        HUDManager::victoria(render, puntaje);
    }
    else {
        bool cine = (e == E_CINE);
        render.centrarCamara(aCelda(jugador.pos[0]), aCelda(jugador.pos[1]));
        DatosHUD d;
        d.vida = jugador.vida < 0 ? 0 : jugador.vida;
        d.vidaMax = jugador.vidaMax;
        d.vidaInfinita = jugador.vidaInfinita;
        d.oleada = oleadas.oleadaActualLL();
        d.enemigos = (int)enemigos.n;
        d.puntaje = puntaje;
        d.mapa = jefeActivo ? "Arena del Jefe" : nombreMapa(mapa);
        d.esperando = esperando && enemigos.n == 0;
        d.escudo = efectos.escudo;
        d.escudoListo = efectos.escudoListo;
        d.escudoTimer = efectos.escudoTimer;
        d.modoPurgatorio = (modo == MODO_PURGATORIO);
        // Hasta MAX_BARRAS_JEFE barras, una por jefe aun vivo del encuentro.
        d.nJefes = 0;
        for (int id = 0; id < NUM_JEFES && d.nJefes < MAX_BARRAS_JEFE; id++) {
            if (!jefesEncuentro[id] || jefesAbatidos[id]) continue;
            if (id == JEFE_JUEGO && cineFase == 0) continue;   // aun no aparece el corazon
            int v = 0, vm = 0;
            if (!vidaDeJefe(id, v, vm)) continue;
            d.jefes[d.nJefes].nombre = nombreJefe(id);
            d.jefes[d.nJefes].vida = v;
            d.jefes[d.nJefes].vidaMax = vm;
            d.nJefes++;
        }

        render.pintarArena(arena, rojoBorde);
        if (!(cine && cineFase == 1)) {
            pintarExtras();
            render.pintarEntidades(arena, jugador, enemigos, proyectiles, corazones);
            render.pintarBombas(bombas);
        }
        if (!cine) HUDManager::dibujar(render, d);
        if (cine) {
            std::vector<std::string> lineas;
            if (cineFase == 0)
                for (int i = 0; i < 4; i++) lineas.push_back(LINEAS_LLEGADA[i]);
            else if (cineFase == 1)
                for (int i = 0; i < 4; i++) lineas.push_back(LINEAS_FINAL[i]);
            HUDManager::dialogo(render, lineas, cineLinea);
        }
        if (e == E_PAUSA) HUDManager::pausa(render);
        if (e == E_TIENDA) HUDManager::tienda(render, tienda, rondasCompletadas, oleadas.oleadaActualLL() + 1);
        if (e == E_FIN) HUDManager::derrota(render, d);
    }
}
// Pinta el buffer y lo manda a la pantalla.
void GameEngine::dibujar() {
    actualizarAudio();
    pintar();
    render.refrescar();
}

// Duerme lo que falte para que el cuadro dure 33 ms, asi el juego va a velocidad pareja.
void GameEngine::controlarTiempo(const timespec& inicio) {
    timespec ahora;
    clock_gettime(CLOCK_MONOTONIC, &ahora);
    long usado = (ahora.tv_sec - inicio.tv_sec) * 1000000000L + (ahora.tv_nsec - inicio.tv_nsec);
    if (usado < NS_CUADRO) {
        timespec dormir = { 0, NS_CUADRO - usado };
        nanosleep(&dormir, nullptr);
    }
}

void GameEngine::celdaLibreAleatoria(int& cx, int& cy) const {
    do {
        cx = 1 + std::rand() % (ARENA_W - 2);
        cy = 1 + std::rand() % (ARENA_H - 2);
    } while (arena.esPared(cx, cy));
}

// Modo de rendimiento: N enemigos (invencibles) y N proyectiles, 1000 cuadros sin
// esperar entre ellos y con semilla fija; mide logica, pintar y refresh por separado.
BenchCuadro GameEngine::benchmark(int n, bool conPantalla) {
    BenchCuadro r;
    r.n = n;
    r.conPantalla = conPantalla;
    if (n < 1) n = 1;
    if (n > MAX_ENT) n = MAX_ENT;

    std::srand(12345);
    if (conPantalla) input.iniciar();
    render.iniciar(conPantalla);
    if (conPantalla && !render.terminalSuficiente()) {
        input.cerrar();
        std::fprintf(stderr, "Terminal muy pequena. Se necesita 80x24.\n");
        return r;
    }
    nuevaPartida(0);
    estados.forzarJugando();
    esperando = false;
    jugador.vida = 1000000000;
    const int BIG = 1000000000;
    for (int i = 0; i < n; i++) {
        int t = (i % 3 != 2) ? SOLDADO : (((i / 3) % 2 == 0) ? ARQUERO : MAGO);
        int cx, cy;
        celdaLibreAleatoria(cx, cy);
        Enemigos::agregar(enemigos, t, BIG, aFijo(cx), aFijo(cy));
    }

    const int CUADROS = 1000;
    const std::vector<Comando> sinComandos;
    long long tTotal = 0, tLogica = 0, tPintar = 0, tRefresco = 0;
    for (int c = 0; c < CUADROS; c++) {
        while (proyectiles.n < (uint32_t)n) {
            int cx, cy;
            celdaLibreAleatoria(cx, cy);
            int d = std::rand() % 4;
            int32_t vx = (d == 2) ? -VEL_PROY_X : (d == 3 ? VEL_PROY_X : 0);
            int32_t vy = (d == 0) ? -VEL_PROY_Y : (d == 1 ? VEL_PROY_Y : 0);
            Proyectiles::crear(proyectiles, aFijo(cx), aFijo(cy), vx, vy);
        }
        long long t0 = ahoraNs();
        logica(sinComandos);
        long long t1 = ahoraNs();
        pintar();
        long long t2 = ahoraNs();
        render.refrescar();
        long long t3 = ahoraNs();
        tLogica += t1 - t0;
        tPintar += t2 - t1;
        tRefresco += t3 - t2;
        tTotal += t3 - t0;
    }
    if (conPantalla) input.cerrar();

    r.cuadros = CUADROS;
    r.total_us = tTotal / 1000.0 / CUADROS;
    r.logica_us = tLogica / 1000.0 / CUADROS;
    r.pintar_us = tPintar / 1000.0 / CUADROS;
    r.refresco_us = tRefresco / 1000.0 / CUADROS;
    return r;
}

// Ayuda de linea de comandos.
static void uso(const char* prog) {
    std::printf("Uso:\n");
    std::printf("  %s                                   jugar (el mapa cambia al azar en cada oleada)\n", prog);
    std::printf("  %s --bench N [--sin-pantalla]\n", prog);
    std::printf("      mide el rendimiento con N enemigos y N proyectiles (1 <= N <= %d)\n", MAX_ENT);
}

// Sin argumentos juega; con --bench N [--sin-pantalla] corre el modo de rendimiento.
int main(int argc, char** argv) {
    int bench = 0;
    bool sinPantalla = false;
    for (int i = 1; i < argc; i++) {
        if (!std::strcmp(argv[i], "--bench") && i + 1 < argc) {
            bench = std::atoi(argv[++i]);
            if (bench < 1 || bench > MAX_ENT) {
                uso(argv[0]);
                return 1;
            }
        }
        else if (!std::strcmp(argv[i], "--sin-pantalla")) {
            sinPantalla = true;
        }
        else if (!std::strcmp(argv[i], "--ayuda") || !std::strcmp(argv[i], "-h")) {
            uso(argv[0]);
            return 0;
        }
        else {
            uso(argv[0]);
            return 1;
        }
    }

    std::setlocale(LC_ALL, "");
    instalarSenales();
    GameEngine juego;

    if (bench > 0) {
        bool conPantalla = !sinPantalla && isatty(STDIN_FILENO) && isatty(STDOUT_FILENO);
        BenchCuadro b = juego.benchmark(bench, conPantalla);
        if (b.cuadros == 0) return 1;
        reporteBench(b);
        return 0;
    }

    if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO)) {
        std::fprintf(stderr, "El juego necesita una terminal interactiva.\n");
        return 1;
    }
    return juego.ejecutar();
}
