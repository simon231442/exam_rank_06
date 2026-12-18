/* ************************************************************************** */
/*  mini_serv.c — version commentée                                           */
/*                                                                            */
/*  Le code est identique à ta référence : seuls les commentaires sont        */
/*  ajoutés. Les liens vers tes schémas IRC sont signalés ainsi :             */
/*    [SOCKET n]  -> étape n de shema_socket.txt                              */
/*    [EPOLL x.y] -> étape x.y de epoll_shema_de_flux.txt                     */
/*    ⚠️          -> point fragile de la référence (voir la fin du fichier)   */
/* ************************************************************************** */

#include <string.h>       // strlen, strcpy, strcat, bzero
#include <unistd.h>       // write, close
#include <stdlib.h>       // malloc, calloc, free, atoi, exit
#include <stdio.h>        // sprintf
#include <netinet/ip.h>   // socket, bind, listen, accept, send, recv, select, sockaddr_in, htons/htonl, fd_set et FD_*

/* ======================= VARIABLES GLOBALES ================================ */
/* Globales = pas besoin de les passer à chaque fonction (gain de temps à l'exam). */

int		count = 0, max_fd = 0;
// count  : prochain id à attribuer (0 pour le 1er client, puis +1 à chaque fois).
// max_fd : plus grand fd surveillé. select() a besoin de "max_fd + 1" et la
//          boucle principale parcourt les fd de 0 à max_fd.
//          [EPOLL 1] epoll n'en a pas besoin : le noyau garde les fd surveillés
//          dans son arbre (rbr). Avec select, c'est toi qui tiens ce compte.

int		ids[FD_SETSIZE];
// ids[fd] = id du client qui utilise ce fd. FD_SETSIZE vaut 1024 : le nombre
// maximal de fd que select sait gérer, donc ce tableau couvre tous les cas.
// [EPOLL 2] remplace epoll_data.ptr : au lieu d'un pointeur vers un objet
// client, on range les infos du client dans des tableaux indexés par son fd.

char	*msgs[FD_SETSIZE];
// msgs[fd] = tampon d'accumulation du client : ce qu'il a envoyé mais qui ne
// forme pas encore une ligne complète (pas encore de '\n').
// Même rôle que le buffer de lecture de chaque client dans ton ft_irc.

fd_set	rfds, wfds, afds;
// fd_set = ensemble de bits, un bit par fd (manipulé avec FD_SET/FD_CLR/FD_ISSET).
// afds ("all") : TOUS les fd surveillés (serveur + clients). C'est la liste
//                de référence, l'équivalent de l'arbre d'intérêt d'epoll [EPOLL 1-2].
// rfds ("read") : copie de afds passée à select ; au retour, select n'y laisse
//                 que les fd prêts en lecture.           -> équivalent EPOLLIN
// wfds ("write"): idem pour les fd prêts en écriture.   -> équivalent EPOLLOUT
// [EPOLL 3] rfds + wfds jouent le rôle de ton tableau events[] : c'est là que
// "revient" l'information sur ce qui est prêt.

char	buf_read[1001], buf_write[42];
// buf_read  : reçoit les octets bruts de recv() (⚠️ voir note 2 en bas).
// buf_write : sert à fabriquer les messages du serveur avec sprintf.
//             42 suffit : "server: client " + 10 chiffres max + " just arrived\n" + '\0'.



// COPY
/* ============ FONCTIONS FOURNIES DANS LE main.c DU SUJET ====================
** Tu les recopies telles quelles depuis le main.c donné à l'examen.          */

int extract_message(char **buf, char **msg)
// But : si *buf contient un '\n', coupe la 1re ligne.
//   *msg reçoit la ligne (avec son '\n'), *buf reçoit le reste (nouvelle allocation).
// Retour : 1 = une ligne extraite, 0 = pas de ligne complète, -1 = échec d'allocation.
{
	char	*newbuf;   // futur tampon : ce qui reste après la ligne extraite
	int	i;         // position de lecture dans *buf

	*msg = 0;                         // par défaut, aucun message extrait
	if (*buf == 0)                    // tampon vide (client qui n'a encore rien envoyé)
		return (0);                   // -> rien à extraire
	i = 0;
	while ((*buf)[i])                 // parcourt le tampon caractère par caractère
	{
		if ((*buf)[i] == '\n')        // fin de ligne trouvée
		{
			newbuf = calloc(1, sizeof(*newbuf) * (strlen(*buf + i + 1) + 1));
			// alloue la place pour tout ce qui suit le '\n' (+1 pour le '\0')
			if (newbuf == 0)          // échec d'allocation
				return (-1);
			strcpy(newbuf, *buf + i + 1);   // copie le reste dans le nouveau tampon
			*msg = *buf;              // le message EST l'ancien tampon (pas de copie)...
			(*msg)[i + 1] = 0;        // ...coupé juste après le '\n'
			*buf = newbuf;            // le client garde désormais seulement le reste
			return (1);               // une ligne a été extraite
		}
		i++;
	}
	return (0);                       // pas de '\n' : on attend la suite du message
}

char *str_join(char *buf, char *add)
// But : renvoie une nouvelle chaîne = buf + add, et libère l'ancien buf.
// Sert à ajouter ce que recv vient de lire au tampon du client.
// Retour : la nouvelle chaîne, ou 0 si l'allocation échoue.
{
	char	*newbuf;   // résultat
	int		len;       // longueur de buf

	if (buf == 0)                     // tampon encore vide
		len = 0;
	else
		len = strlen(buf);
	newbuf = malloc(sizeof(*newbuf) * (len + strlen(add) + 1));   // ancien + nouveau + '\0'
	if (newbuf == 0)
		return (0);
	newbuf[0] = 0;                    // chaîne vide, pour que strcat parte du début
	if (buf != 0)
		strcat(newbuf, buf);          // copie l'ancien contenu
	free(buf);                        // libère l'ancien tampon (free(NULL) ne fait rien)
	strcat(newbuf, add);              // ajoute les nouveaux octets
	return (newbuf);
}

// COPY END



/* ======================= FONCTIONS UTILITAIRES ============================= */

void fatal_error( void ) {
// Exigence du sujet : échec d'un appel système ou d'une allocation -> ce message.

	write(2, "Fatal error\n", 12);   // fd 2 = stderr ; 12 = longueur exacte de la chaîne
	exit(1);                         // code de retour 1, comme le demande le sujet
}

void notify(int author, char *msg) {
// Envoie msg à tous les clients sauf l'auteur.
// C'est ta diffusion à un canal dans ft_irc, mais vers tous les clients.

	for (int fd = 0; fd < max_fd; fd++) {
	// parcourt les fd un par un (⚠️ "<" et non "<=" : voir note 1 en bas)
		if (FD_ISSET(fd, &wfds) && fd != author)
		// FD_ISSET(fd, &wfds) : select a dit que ce fd est prêt en écriture.
		//   [EPOLL 4.2.3] équivaut à "events & EPOLLOUT".
		//   C'est ce qui garantit que send() ne bloquera pas (sujet ligne 17).
		//   Un client "paresseux" qui ne lit pas n'est pas dans wfds :
		//   il est simplement sauté, jamais déconnecté (sujet ligne 13).
		//   Le socket serveur n'y est jamais : un socket en écoute n'est pas
		//   signalé "prêt en écriture", donc on ne lui envoie rien.
			send(fd, msg, strlen(msg), 0);
			// [SOCKET 7] envoie directement, sans file d'attente : le sujet
			// demande d'envoyer "aussi vite que possible", sans tampon inutile.
			// Flag 0 = aucune option.
	}
}

void send_msg(int client) {
// Découpe le tampon du client en lignes et diffuse chaque ligne précédée de
// "client %d: ". Exigence du sujet : le préfixe devant CHAQUE ligne.

	char *msg;   // reçoit chaque ligne extraite

	while(extract_message(&(msgs[client]), &msg)) {
	// tant qu'il reste au moins une ligne complète dans le tampon du client
	// (⚠️ -1 est aussi "vrai" en C : voir note 3 en bas)
		sprintf(buf_write, "client %d: ", ids[client]);   // fabrique le préfixe
		notify(client, buf_write);    // 1) envoie le préfixe aux autres
		notify(client, msg);          // 2) envoie la ligne elle-même
		free(msg);                    // la ligne était l'ancien tampon : on la libère
	}
	// En sortie de boucle, msgs[client] ne contient plus que la fin incomplète
	// (sans '\n'), qui attendra le prochain recv.
}

void disconnect_client(int client) {
// [EPOLL 4.2.4] équivaut à ton bloc EPOLLHUP/EPOLLERR : close + epoll_ctl(DEL).

	sprintf(buf_write, "server: client %d just left\n", ids[client]);   // message exigé par le sujet
	notify(client, buf_write);        // prévient tous les autres clients
	free(msgs[client]);               // libère ce qui restait dans son tampon (évite la fuite)
	FD_CLR(client, &afds);            // retire le fd de la liste surveillée
	                                  // [EPOLL] = epoll_ctl(epfd, EPOLL_CTL_DEL, fd, NULL)

	if (client == max_fd) {
	// si on retire le plus grand fd, il faut trouver le nouveau maximum
	// (epoll n'a pas ce problème : pas de max_fd).
		for (int fd = max_fd - 1; fd > 2; fd--) {
		// descend à partir de max_fd - 1 ; 0, 1, 2 = stdin/stdout/stderr, jamais des clients
			if (FD_ISSET(fd, &afds)) {   // premier fd encore surveillé trouvé
				max_fd = fd;             // c'est le nouveau maximum
				break ;
			}
		}
		// Le socket serveur est toujours dans afds : la boucle le trouve au pire.
	}

	close(client);                    // [SOCKET 8] ferme le fd : aucune fuite de fd
}

void register_client(int client) {
// [EPOLL 4.2.1] partie "Ajouter client à epoll" de ton schéma.

	max_fd = client > max_fd ? client : max_fd;   // met à jour le plus grand fd si besoin
	ids[client] = count++;            // donne l'id courant, puis incrémente (0, 1, 2…)
	msgs[client] = NULL;              // tampon vide (important si le fd a déjà servi)
	FD_SET(client, &afds);            // ajoute le fd à la liste surveillée
	                                  // [EPOLL 2] = epoll_ctl(epfd, EPOLL_CTL_ADD, client, &ev)
	sprintf(buf_write, "server: client %d just arrived\n", ids[client]);   // message exigé
	notify(client, buf_write);        // prévient tous les autres (pas le nouveau)
	// Le nouveau client n'est pas encore dans wfds (copie faite avant select),
	// donc il ne reçoit pas non plus ce message : c'est bien le comportement voulu.
}

int create_socket( void ) {
// [SOCKET 1] création du socket d'écoute.

	max_fd = socket(AF_INET, SOCK_STREAM, 0);
	// AF_INET = IPv4, SOCK_STREAM = TCP, 0 = protocole par défaut (TCP).
	// Le premier fd créé est forcément le plus grand pour l'instant -> max_fd.
	if (max_fd < 0)                   // -1 = erreur
		fatal_error();                // le sujet exige "Fatal error" avant accept
	FD_SET(max_fd, &afds);            // le socket serveur est surveillé lui aussi
	                                  // [EPOLL 2] = ajout du server_socket à epoll
	return max_fd;
}

/* ============================== MAIN ======================================== */

int main(int argc, char **argv) {

	if (argc < 2) {                   // aucun port fourni
		write(2, "Wrong number of arguments\n", 26);   // message exact du sujet, sur stderr
		exit(1);
	}

	FD_ZERO(&afds);                   // met tous les bits à 0 : aucun fd surveillé au départ
	                                  // [EPOLL 1] ≈ epoll_create1 : on démarre une liste vide
	int sockfd = create_socket();     // [SOCKET 1] socket d'écoute, déjà ajouté à afds

	/* [SOCKET 2] setsockopt : PAS de configuration ici, setsockopt n'est pas
	** dans les fonctions autorisées. */

	struct sockaddr_in servaddr;      // [SOCKET 3] structure d'adresse IPv4
	bzero(&servaddr, sizeof(servaddr));   // tout à zéro (champs de remplissage compris)

	servaddr.sin_family = AF_INET;    // famille IPv4
	servaddr.sin_addr.s_addr = htonl(2130706433);
	// 2130706433 = 127.0.0.1 écrit comme un seul entier (127*2^24 + 1).
	// Différence avec ton schéma : pas INADDR_ANY (0.0.0.0) ; le sujet impose
	// d'écouter seulement sur 127.0.0.1.
	// htonl : "host to network long", passe l'entier dans l'ordre d'octets du réseau.
	servaddr.sin_port = htons(atoi(argv[1]));
	// atoi : "8080" -> 8080 ; htons : même conversion, pour un entier de 16 bits (short).

	if ((bind(sockfd, (const struct sockaddr *)&servaddr, sizeof(servaddr))) != 0)
	// [SOCKET 3] attache le socket à 127.0.0.1:port. Le cast est nécessaire :
	// bind attend un sockaddr générique.
		fatal_error();                // ex. port déjà utilisé -> erreur avant accept
	if (listen(sockfd, SOMAXCONN))
	// [SOCKET 4] passe le socket en écoute. SOMAXCONN = taille maximale de la file
	// des connexions en attente (le "backlog" de ton schéma).
		fatal_error();

	while(1) {
	// [EPOLL 4] boucle principale

		rfds = wfds = afds;
		// select ÉCRASE les ensembles qu'on lui donne : il faut recopier la liste
		// de référence à chaque tour. Grande différence avec epoll, qui garde la
		// liste d'intérêt dans le noyau entre deux appels.

		if (select(max_fd + 1, &rfds, &wfds, NULL, NULL) < 0)
		// [EPOLL 4.1] = epoll_wait(epfd, events, MAX_EVENTS, -1)
		// max_fd + 1 : select vérifie les fd de 0 à max_fd.
		// &rfds / &wfds : à surveiller en lecture / en écriture.
		// NULL (3e set) : pas de surveillance des "exceptions".
		// NULL (timeout) : attend sans limite (= le -1 d'epoll_wait).
			fatal_error();

		for (int fd = 0; fd <= max_fd; fd++) {
		// [EPOLL 4.2] boucle de traitement. Différence : epoll te donne
		// directement les nfds fd prêts ; avec select, on teste chaque fd.
			if (!FD_ISSET(fd, &rfds))   // ce fd n'a rien à lire -> suivant
				continue ;              // [EPOLL 4.2.2] = test "events & EPOLLIN"

			if (fd == sockfd) {
			// [EPOLL 4.2.1] "lisible" sur le socket serveur = nouvelle connexion
				int client_fd = accept(sockfd, NULL, NULL);
				// [SOCKET 5] crée le fd du client. NULL, NULL : on ne veut pas
				// connaître l'adresse du client.
				// Pas de fcntl(O_NONBLOCK) ici (interdit) : c'est select qui
				// garantit que les appels ne bloquent pas.
				if (client_fd > 0) {
				// accept a réussi. Une erreur ici ne quitte pas le programme :
				// on accepte déjà des connexions, "Fatal error" ne s'applique plus.
					register_client(client_fd);
					break ;
					// afds et max_fd viennent de changer, et rfds/wfds sont
					// périmés : on retourne à select pour un état frais.
				}
			} else {
			// [EPOLL 4.2.2] fd client lisible : données reçues OU déconnexion
				int bytes = recv(fd, buf_read, 1001, 0);
				// [SOCKET 7] lit au plus 1001 octets (⚠️ voir note 2 en bas)
				if (bytes <= 0) {
				// 0 = le client a fermé la connexion (= EPOLLHUP dans ton schéma)
				// <0 = erreur. Dans les deux cas : on le déconnecte.
					disconnect_client(fd);
					break ;           // les ensembles ont changé -> retour à select
				}
				buf_read[bytes] = '\0';   // termine la chaîne pour pouvoir utiliser str_join/strlen
				msgs[fd] = str_join(msgs[fd], buf_read);
				// ajoute ces octets au tampon du client : un message peut arriver
				// en plusieurs morceaux (ex. nc avec Ctrl+D au milieu d'une ligne)
				send_msg(fd);         // diffuse toutes les lignes complètes
			}
		}
	}
	return 0;   // jamais atteint (boucle infinie), mais main doit retourner un int
}

/* ======================== ⚠️ POINTS FRAGILES ================================
**
** 1. notify : "fd < max_fd" oublie le client qui a le plus grand fd.
**    La boucle de main utilise "fd <= max_fd". Ici, le client au fd le plus
**    grand ne reçoit jamais les messages des autres (sauf après une
**    déconnexion qui fait baisser max_fd). Correction : "<=".
**
** 2. recv(fd, buf_read, 1001, 0) puis buf_read[bytes] = '\0' :
**    si recv lit 1001 octets, on écrit buf_read[1001], une case après la fin
**    du tableau (dépassement). Correction : lire au plus 1000 octets
**    (sizeof(buf_read) - 1), pour garder une case pour le '\0'.
**
** 3. Échecs d'allocation ignorés :
**    - str_join peut renvoyer 0 : il faudrait alors appeler fatal_error.
**    - extract_message peut renvoyer -1, ce qui est "vrai" pour le while :
**      msg vaut alors 0 et strlen(0) fait planter le programme.
**      Le sujet exige "Fatal error" dans ce cas.
**
** 4. (mineur) "argc < 2" accepte aussi trop d'arguments. Le sujet parle de
**    "Wrong number of arguments" : "argc != 2" correspond mieux au message.
** ========================================================================== */
