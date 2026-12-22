#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <netinet/ip.h>

int fdmax = 0, count = 0;
char	rbuff[1001], wbuff[42];
int		ids[FD_SETSIZE];
char	*msgs[FD_SETSIZE];
fd_set	afds, rfds, wfds;

void	fatal_error(void)
{
	write(2, "Fatal error\n", 12);
	exit(1);
}

//int socket(int domain, int type, int protocol);
int		create_socket()
{
	fdmax = socket(AF_INET, SOCK_STREAM, 0);
	if (fdmax < 0)
		fatal_error();
	FD_SET(fdmax, &afds);
	return fdmax;
}

//ssize_t send(int sockfd, const void *buf, size_t len, int flags);
void	notify(int author, char *msg)
{
	for (int fd = 0; fd <= fdmax; fd++)
	{
		if (FD_ISSET(fd, &wfds) && fd != author)
			send(fd, msg, strlen(msg), 0)
	}
}

void	register_client(int client)
{
	if (fdmax < client)
		fdmax = client;
	FD_SET(client, &afds);
	ids[client] = count++;
	msgs[client] = NULL;
	sprintf(wbuff, "server: client %d just arrived\n", ids[client]);
	notify(client, wbuff);
}

//int bind(int sockfd, const struct sockaddr *addr, socklen_t addrlen);-1
//int listen(int sockfd, int backlog); -1
//int select(int nfds, fd_set *readfds, fd_set *writefds, fd_set *exceptfds, struct timeval *timeout);
//int accept(int sockfd, struct sockaddr *addr, socklen_t *addrlen);

int		main(int ac, char *av[])
{
	int			sockfd;
	struct sockaddr_in	servaddr;
	if (ac != 2)
	{
		write(2, "Wrong number of arguments\n", 26);
		exit(1);
	}
	FD_ZERO(&afds);
	sockfd = create_socket(void);
	bzero(&servaddr, sizeof(servaddr));
	servaddr.sin_family = AF_INET;
	servaddr.sin_port = htons(atoi(av[1]));
	servaddr.sin_addr.s_addr = htonl(0x7F000001);
	
	if (bind(sockfd, (const struct sockaddr*)&servaddr, sizeof(seraddr)) < 0)
		fatal_error();
	if (listen(sockfd, SOMAXCONN) < 0)
		fatal_error();

	while (1)
	{
		rfds = wfds = afds;
		if (select(fdmax + 1, &rfds, &wfds, NULL, NULL) < 0)
			fatal_error();
		for (int fd = 0; fd <= fdmax; fd++)
		{
			if (!FD_ISSET(fd, &rfds))
				continue;
			if (fd == sockfd)
			{
				int client = accept(fd, NULL, NULL);
				if (client > 0)
				{
					register_client(client);
					break;
				}
			}
			else
			{
				int bytes = recv(fd, rbuff, 1000, 0);
				if (bytes <= 0)
				{
					disconnect_client(fd);
					break;
				}
				rbuff[bytes] = '\0';
				msgs[fd] = str_join(&msgs[fd], &rbuff);
				if (!msg[fd])
					fatal_error();
				send_message(fd)
	}
	return 0;
}

//ssize_t recv(int sockfd, void *buf, size_t len, int flags);
 //          struct sockaddr_in {
 //              sa_family_t    sin_family; /* address family: AF_INET */
   //            in_port_t      sin_port;   /* port in network byte order */
     //          struct in_addr sin_addr;   /* internet address */
//           };

